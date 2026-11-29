#include "arithmetic_expression.hh"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

#define LOWEST_PRIO_OP '#'
#define FLG_NEGATIVE -1
#define FLG_ACTIVE 1

#define E_DEV_ERROR 1       // ERROR happened during development, *must* to be fixed by coding
#define E_INPUT_ERROR 10    // *fundamental* parse error
#define E_SYNTAX 20         // parse error
#define E_GRAMMAR 30        // language rule error
#define E_EVALUATE 50       // evaluating error
#define E_RUN 89
#define E_SHOULD_NOT_HAPPEN 99

// LLL_GEN_INSTRUCT: show instruct, to combine other log, use LLL_GEN_INSTRUCT + log_level (::dia)

#define instruct(op, opd)                                               \
    do {                                                                \
        if (g__log__mode_instruct) {                                    \
            int indent = g_lcb_count*4;                                 \
            if (g__log__mode_instruct_dia) fprintf(stderr,"%s%s:%03d:%02d %02d: ", g_ln_count&1?"\033[48;2;55;55;55m":"", g_filename, g_ln_count, (int)(g__log__cur_pos - g__log__line_begin + 1), indent+1); \
            const char*s = "\0";                                        \
            if (g__log__line_content_showed_map.find(g_ln_count) == g__log__line_content_showed_map.end()) { \
                s = g__log__line_content;                               \
                g__log__line_content_showed_map[g_ln_count]=1;          \
            }                                                           \
            if (g__log__mode_instruct_dia) fprintf(stderr,"%*s", indent, ""); \
            if (op[0] == '\0') {                                        \
                fprintf(stderr, "%-15s %-*s", "", 28 - indent, "");     \
            } else {                                                    \
                if (op[strlen(op)-1] == ':') fprintf(stderr, "%-15s %-*s", op, 28- indent, opd); \
                else fprintf(stderr, "    %-11s %-*s", op, 28 - indent, opd); \
            }                                                           \
            if (g__log__mode_instruct_dia) fprintf(stderr," | %03d:%02d %-50s", g_ln_count, (int)(g__log__cur_pos - g__log__line_begin + 1), s); \
            if (g__log__mode_instruct_dia) fprintf(stderr," | %04d %-30s%s\n", __LINE__, __func__, "\033[0m"); \
            else fprintf(stderr,"\n");                                  \
        }                                                               \
    } while (0)

#define print(...)                                                      \
    do {                                                                \
        if (g__log__level & 1) {                                        \
            fprintf(stderr,"%s:%04d: info %9s | %s:%02d:%02d %s:%d | ", __FILE__, __LINE__, __func__, g_filename, g_ln_count, (int)(g__log__cur_pos - g__log__line_begin + 1), g_scope_name.c_str(), g_depth); \
            fprintf(stderr,__VA_ARGS__);                                \
            fprintf(stderr,"\n");                                       \
        }                                                               \
    } while (0)

#define printnoln(...)                                                  \
    do {                                                                \
        if (g__log__level & 1) {                                        \
            fprintf(stderr,"%s:%04d: info %9s | %s:%02d:%02d %s:%d | ", __FILE__, __LINE__, __func__, g_filename, g_ln_count, (int)(g__log__cur_pos - g__log__line_begin + 1), g_scope_name.c_str(), g_depth); \
            fprintf(stderr,__VA_ARGS__);                                \
        }                                                               \
    } while (0)

#define __print(...)                            \
    do {                                        \
        if (g__log__level & 1) {                \
            fprintf(stderr,__VA_ARGS__);        \
        }                                       \
    } while (0)

#define error(...)                                                      \
    do {                                                                \
        fprintf(stderr,"%s:%04d: error %9s | %s:%02d:%02d %s:%d | ", __FILE__, __LINE__, __func__, g_filename, g_ln_count, (int)(g__log__cur_pos - g__log__line_begin + 1), g_scope_name.c_str(), g_depth); \
        fprintf(stderr,__VA_ARGS__);                                    \
        fprintf(stderr,"\n");                                           \
    } while (0)

#define errornoln(...)                                                  \
    do {                                                                \
        fprintf(stderr,"%s:%04d: error %9s | %s:%02d:%02d %s:%d | ", __FILE__, __LINE__,__func__, g_filename, g_ln_count, (int)(g__log__cur_pos - g__log__line_begin + 1), g_scope_name.c_str(), g_depth); \
        fprintf(stderr,__VA_ARGS__);                                    \
    } while (0)

#define __error(...)                            \
    do {                                        \
        fprintf(stderr,__VA_ARGS__);            \
    } while (0)

#define warn(...)                                                       \
    do {                                                                \
        if (g__log__level & 1) {                                        \
            fprintf(stderr,"%s:%04d: warning %9s | %s:%02d:%02d %s:%d | ", __FILE__, __LINE__, __func__, g_filename, g_ln_count, (int)(g__log__cur_pos - g__log__line_begin + 1), g_scope_name.c_str(), g_depth); \
            fprintf(stderr,__VA_ARGS__);                                \
            fprintf(stderr,"\n");                                       \
        }                                                               \
    } while (0)                                                         \

int g__log__level = 0;
bool g__log__mode_instruct = false;
bool g__log__mode_instruct_dia = false;
int g_depth = 0;
int g_ln_count = 1;             // FIXME: should be re-set too loop start ln when loop back
int g_lcb_count = 0;

std::string g_scope_name = "G";
const char *g_filename = NULL;

const char *g__log__cur_pos = NULL;
const char *g__log__line_begin = NULL;
const char *g__log__line_end = NULL;
char g__log__line_content[200];
std::unordered_map<int,int> g__log__line_content_showed_map={};

bool g__log__parse_pos_changed = false;
bool g__log__cur_c_newline = false;

ArithmeticExpression::ArithmeticExpression(
    const std::string& infix_expression,
    int depth,
    int lcb_count,
    std::unordered_map<std::string,std::unordered_map<int,double>> idf_map, // FIXME: [2026-10-21] not memory-saving friendly
    std::unordered_map<std::string,double> pre_defined_idf_map,
    ContextType contextType,
    int log_level,
    const char* filename
    )
    : m_depth(depth),
      m_state_prev(ST_UPPER),
      m_state(ST_BGN),
      m_state_next_certained(ST_UPPER),

      m_arithmetic_expression(infix_expression),
      m_parse_pos(0),

      m_stmt_count(0),
      m_ln_count(1),
      m_lp_count(0),
      m_lcb_count_init(lcb_count),
      m_lcb_count(lcb_count),

      m_function_declare_cur_name(""),
      m_function_declare_cur_argidfs({}),
      m_function_declare_map({}),
      m_function_declare_exec_begin_name_map({}),

      m_expect_char_types({}),

      m_id(""),
      m_id_spc_occurred(false),

      m_stmt_assign_key("")
{
    m_token_idx = 0;

    m_opr_stack.setName("m_opr_stack");
    m_opr_stack.setLogLevel(log_level);
    pushOpr(LOWEST_PRIO_OP);

    m_opd_stack.setName("m_opd_stack");
    m_opd_stack.setLogLevel(log_level);
    m_opd_stack.push({m_token_idx, -9, OPD_STACK_BOTTOM_BASE, 0, ""}); // to ensure top() always have stuff to avoid break

    m_ctxt_stack.setName("m_ctxt_stack");
    m_ctxt_stack.setLogLevel(log_level);
    m_ctxt_stack.push(CTXT_STACK_BOTTOM_BASE); // to ensure top() always have stuff to avoid break
    m_ctxt_stack.push(contextType);

    m_fnargscnt_stack.setName("m_fnargscnt_stack");
    m_fnargscnt_stack.setLogLevel(log_level);

    // FIXME: [2026-10-27] idf store should be global, so nested code can re-assign value to global var
    // one way it to can use setMeta to use referer, or use global var directly.
    m_idf_map = idf_map;
    m_idf_pre_defined_scoped_map = pre_defined_idf_map;
    m_idf_outer_scope_reassigned_map = {};

    g__log__level = log_level;
    print("g__log__level: %d", g__log__level);

    g_filename = filename != NULL? filename: "";

    m_mode_execute = g__log__level & LLL_EXECUTE_AT_COMPILE_TIME;
    m_mode_instruct = g__log__level & LLL_GEN_INSTRUCT;
    g__log__mode_instruct = m_mode_instruct;
    g__log__mode_instruct_dia = g__log__level & LLL_GEN_INSTRUCT_DIA;

    dia("ArithmeticExpression:+");
}

ArithmeticExpression::StateInfo
ArithmeticExpression::m_state_info[] = {
    // NOTE: keep order same as that declared in enum State
    {ST_BGN, "ST_BGN"},
    {ST_OPR, "ST_OPR"},
    {ST_NUM, "ST_NUM"},
    {ST_LPS, "ST_LPS"},
    {ST_RPS, "ST_RPS"},
    {ST_FLG, "ST_FLG"},
    {ST_IDF, "ST_IDF"},
    {ST_LCB, "ST_LCB"},
    {ST_RCB, "ST_RCB"},
    {ST_CLN, "ST_CLN"},

    {ST_UNC, "ST_UNC"}, // uncertained
    {ST_ERR, "ST_ERR"},
    {ST_STT, "ST_STT"},         // statement terminal
    // to add
    {ST_UPPER, "ST_UPPER"}
};

ArithmeticExpression::StateTable
ArithmeticExpression::m_state_table[ST_UPPER][CT_UPPER] = {
    // state table Description:
    ///////////////////////////////////////////////////////////////////////////////////////////////
    // // each Row stands for current state                                                      //
    // // each Column stands for the type of char will be processed                              //
    // // in each Table Entry,                                                                   //
    // //    the first item  is the next program state if the transition successfully processed, //
    // //    the second item is the type of process action of the transition                     //
    ///////////////////////////////////////////////////////////////////////////////////////////////
    // Code:
    //             CT_SPC            CT_OP             CT_NUM 0-9        CT_LP (           CT_RP )           CT_FLG -+         CT_ALP            CT_CMA ,          CT_SMC ;          CT_SEQ =          CT_AMP &          CT_VBR |          CT_EXM !          CT_LCB {          CT_RCB }          CT_CLN :          CT_DBQ "          AT_SLH /
    //
    /* ST_BGN */ {{AT_SPC, ST_BGN}, {AT_ERR, ST_ERR}, {AT_NUM, ST_NUM}, {AT_LPS, ST_LPS}, {AT_RPS, ST_UNC}, {AT_FLG, ST_FLG}, {AT_ALP, ST_IDF}, {AT_ERR, ST_ERR}, {AT_SMC, ST_STT}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_EXM, ST_OPR}, {AT_LCB, ST_LCB}, {AT_RCB, ST_RCB}, {AT_ERR, ST_ERR}, {AT_DBQ, ST_NUM}, {AT_SLH, ST_UNC}},
    /* ST_OPR */ {{AT_SPC, ST_OPR}, {AT_ERR, ST_ERR}, {AT_NUM, ST_NUM}, {AT_LPS, ST_LPS}, {AT_ERR, ST_ERR}, {AT_FLG, ST_FLG}, {AT_ALP, ST_IDF}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_EXM, ST_OPR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_DBQ, ST_NUM}, {AT_SLH, ST_UNC}},
    /* ST_NUM */ {{AT_SPC, ST_NUM}, {AT_OPR, ST_OPR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_RPS, ST_RPS}, {AT_OPR, ST_OPR}, {AT_ERR, ST_ERR}, {AT_CMA, ST_BGN}, {AT_SMC, ST_STT}, {AT_SEQ, ST_UNC}, {AT_AMP, ST_UNC}, {AT_VBR, ST_UNC}, {AT_ERR, ST_ERR}, {AT_LCB, ST_LCB}, {AT_RCB, ST_RCB}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_SLH, ST_UNC}},
    /* ST_LPS */ {{AT_SPC, ST_LPS}, {AT_ERR, ST_ERR}, {AT_NUM, ST_NUM}, {AT_LPS, ST_LPS}, {AT_ERR, ST_ERR}, {AT_FLG, ST_FLG}, {AT_ALP, ST_IDF}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_EXM, ST_OPR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_DBQ, ST_NUM}, {AT_SLH, ST_UNC}},
    /* ST_RPS */ {{AT_SPC, ST_RPS}, {AT_OPR, ST_OPR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_RPS, ST_RPS}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_CMA, ST_BGN}, {AT_SMC, ST_STT}, {AT_SEQ, ST_UNC}, {AT_AMP, ST_UNC}, {AT_VBR, ST_UNC}, {AT_ERR, ST_ERR}, {AT_LCB, ST_LCB}, {AT_RCB, ST_RCB}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_SLH, ST_UNC}},
    /* ST_FLG */ {{AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_NUM, ST_NUM}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ALP, ST_IDF}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_EXM, ST_OPR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_SLH, ST_UNC}},
    /* ST_IDF */ {{AT_SPC, ST_UNC}, {AT_OPR, ST_OPR}, {AT_ALP, ST_IDF}, {AT_LPS, ST_BGN}, {AT_RPS, ST_RPS}, {AT_FLG, ST_FLG}, {AT_ALP, ST_IDF}, {AT_CMA, ST_BGN}, {AT_SMC, ST_STT}, {AT_SEQ, ST_UNC}, {AT_AMP, ST_UNC}, {AT_VBR, ST_UNC}, {AT_ERR, ST_ERR}, {AT_LCB, ST_LCB}, {AT_RCB, ST_RCB}, {AT_CLN, ST_CLN}, {AT_CLN, ST_CLN}, {AT_SLH, ST_UNC}},
    /* ST_LCB */ {{AT_SPC, ST_LCB}, {AT_ERR, ST_ERR}, {AT_NUM, ST_NUM}, {AT_LPS, ST_BGN}, {AT_ERR, ST_ERR}, {AT_FLG, ST_FLG}, {AT_ALP, ST_IDF}, {AT_ERR, ST_ERR}, {AT_SMC, ST_STT}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_LCB, ST_LCB}, {AT_NON, ST_UNC}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_SLH, ST_UNC}},
    /* ST_RCB */ {{AT_SPC, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_NON, ST_UNC}, {AT_SLH, ST_UNC}},
    /* ST_RCB */ {{AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_SEQ, ST_UNC}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_ERR, ST_ERR}, {AT_SLH, ST_UNC}},
};

ArithmeticExpression::CharTypeInfo
ArithmeticExpression::m_char_type_info[] = {
    {CT_SPC, " "},
    {CT_OP,  "+-*/^>< && ||"},
    {CT_NUM, "0-9"},
    {CT_LP,  "("},
    {CT_RP,  ")"},
    {CT_FLG, "flag +-"},
    {CT_ALP, "A-Za-z"},
    {CT_CMA, ","},
    {CT_SMC, ";"},
    {CT_SEQ, "="},
    {CT_AMP, "&"},
    {CT_VBR, "|"},
    {CT_EXM, "!"},
    {CT_LCB, "{"},
    {CT_RCB, "}"},
    {CT_CLN, ":"},
    {CT_DBQ, "\""},
    {CT_SLH, "/"},

    {CT_UPPER, "CT_UPPER"}
};

ArithmeticExpression::FunctionMeta
ArithmeticExpression::m_function_meta[FNN_UPPER] = {

    { "fabs", 1, 0},
    { "fmod", 2, 0},
    { "remainder", 2, 0},
    { "ceil", 1, 0},
    { "floor", 1, 0},
    { "round", 1, 0},
    { "trunc", 1, 0},

    { "pow", 2, 0},
    { "sqrt", 1, 0},
    { "cbrt", 1, 0},
    { "hypot", 2, 0},
    { "exp", 1, 0},
    { "exp2", 1, 0},
    { "expm1", 1, 0},
    { "log", 1, 0},
    { "log10", 1, 0},
    { "log2", 1, 0},
    { "log1p", 1, 0},

    { "sin", 1, 0},
    { "cos", 1, 0},
    { "tan", 1, 0},
    { "asin", 1, 0},
    { "acos", 1, 0},
    { "atan", 1, 0},
    { "atan2", 2, 0},

    { "sinh", 1, 0},
    { "cosh", 1, 0},
    { "tanh", 1, 0},
    { "asinh", 1, 0},
    { "acosh", 1, 0},
    { "atanh", 1, 0},

    { "fmin", 2, 0},
    { "fmax", 2, 0},
    { "fdim", 2, 0},
    { "copysign", 2, 0},
    { "isfinite", 1, 0},
    { "isinf", 1, 0},
    { "isnan", 1, 0},
    { "isnormal", 1, 0},
    { "signbit", 1, 0},

    { "int", 1, 0 },
    { "max", 2, 1 },
    { "min", 2, 1 },
    { "cmp", 3, 0 },

    // TODO: { "fnn", min, max }, max = -1 means variable arguments, so for {"print", 0, 1}
    { "print", 1, 0},
    { "printf", 1, 1},
};

const char* ArithmeticExpression::getStateStr(State state) const
{
    if ( state > ST_UPPER || state < ST_BGN ) {
        print("state is not valid, state=\"%d\"", (int)state);
        return m_state_info[ST_UPPER].state_str;
    }
    return m_state_info[state].state_str;
}

int ArithmeticExpression::getPriority(char c)
{
    /* priority order for high to low */
    switch (c) {
    case '(': return 66;
    case '!': return 56;
    case '^': return 55;

    case '*':
    case '/': return 44;

    case '+':
    case '-': return 33;
    case ')': return 22;

    case '>':
    case '<': return 11;

    case 'e': return 9;

    case 'a':
    case 'o': return 5;
    case LOWEST_PRIO_OP: return 0;
    default: return 0;
    }
}

bool ArithmeticExpression::handleAction(ActionType type, char c)
{
    switch (type) {
    case AT_NON: return handleNON();
    case AT_FLG: return handleFLG(c);
    case AT_OPR: return handleOPR(c);
    case AT_NUM: return handleNUM();
    case AT_LPS: return handleLPS();
    case AT_RPS: return handleRPS();
    case AT_ALP: return handleALP(c);
    case AT_SPC: return handleSPC();
    case AT_CMA: return handleCMA();
    case AT_SMC: return handleSMC();
    case AT_SEQ: return handleSEQ();
    case AT_AMP: return handleAMP(); // &
    case AT_VBR: return handleVBR();
    case AT_EXM: return handleEXM();
    case AT_LCB: return handleLCB();
    case AT_RCB: return handleRCB();
    case AT_CLN: return handleCLN();
    case AT_DBQ: return handleDBQ();
    case AT_SLH: return handleSLH();
        // more here
    case AT_ERR: handleERR(); return false;
    default:
        print("no handler found for action type:%d", type);
        return false;
    }
    return false;
}

const char* ArithmeticExpression::getCharTypeStr(CharType ct) const {
    const CharTypeInfo& item = m_char_type_info[ct];
    if (item.char_type != ct) {
        error("*DEV ERROR* unmatched chartype in m_char_type_info, ct=%d, item.char_type=%d", ct, item.char_type);
        exit(E_DEV_ERROR);
    }
    return item.str;
}

CharType ArithmeticExpression::getCharType(int c) {
    if ( ',' == c ) return CT_CMA;
    if ( ' ' == c || '\t' == c || '\n' == c ) {
        return CT_SPC;
    }
    if ( (c <= '9' && c >= '0') || '.' == c ) {
        return CT_NUM;
    }
    if ( (c <= 'Z' && c >= 'A') || (c <= 'z' && c >= 'a') || '_' == c ) {
        return CT_ALP;
    }
    if ( '(' == c ) {
        return CT_LP;
    }
    if ( ')' == c ) {
        return CT_RP;
    }
    if ('/' == c) {             // treat is separately for comment
        return CT_SLH;
    }
    if ( '*' == c || '^' == c || '>' == c || '<' == c) {
        return CT_OP;
    }
    // process CT_OP (+,-) and CT_FLG separately, make
    // sure return right char type
    if ( '+' == c || '-' == c) {
        switch (m_state) {
        case ST_BGN:
        case ST_OPR:
        case ST_LPS:
        case ST_FLG: return CT_FLG;
        case ST_NUM:
        case ST_IDF:
        case ST_RPS: return CT_OP;
        default:
            error("undefined charType: %c applied to state:%d", c, m_state);
            break;
        }
    }

    if ( ';' == c) return CT_SMC;
    if ( '=' == c) return CT_SEQ;
    if ( '&' == c) return CT_AMP;
    if ( '|' == c) return CT_VBR;
    if ( '!' == c) return CT_EXM;
    if ( '{' == c) return CT_LCB;
    if ( '}' == c) return CT_RCB;
    if ( ':' == c) return CT_CLN;
    if ( '"' == c) return CT_DBQ;

    return CT_UPPER;
}

int ArithmeticExpression::fnn2fni(const std::string& fnn) {
    for (int i=0; i<FNN_UPPER; i++) {
        if (fnn == m_function_meta[i].name) {
            return i;
        }
    }
    error("unsupported function name: %s", m_id.c_str());
    error("\"function\" keyword missed, suggest: \"function fn(...)\"");
    exit(E_GRAMMAR);
}

std::string ArithmeticExpression::fni2fnn(const int fni) {
    return m_function_meta[fni].name;
}

void ArithmeticExpression::syntax(ContextType t) {
    errornoln("syntax:\n");
    switch(t) {
    case STMT_IF:
    case STMT_IF_COND:
    case STMT_IF_BLOCK: {
        errornoln("\t`if condition {}`\n");
        errornoln("\u200B\n");
        errornoln("\tif `condition` starts with '(', the space after `if` is optional\n");
        break;
    }
    case STMT_ELIF:
    case STMT_ELIF_COND:
    case STMT_ELIF_BLOCK: {
        errornoln("\t`if condition {} elif condition {}`\n");
        errornoln("\t`if condition {} elif condition {} else {}`\n");
        errornoln("\u200B\n");
        errornoln("\tif `condition` of `elif` starts with '(', the space after `elif` is optional\n");
        break;
    }
    case STMT_ELSE:
    case STMT_ELSE_BLOCK: {
        errornoln("\t`if condition {} else {}`\n");
        errornoln("\t`if condition {} elif condition {} else {}`\n");
        errornoln("\u200B\n");
        errornoln("\tspace between `else` and `{` is optional\n");
        break;
    }

    case STMT_WHILE:
    case STMT_WHILE_COND:
    case STMT_WHILE_BLOCK: {
        errornoln("\t`while condition {}`\n");
        errornoln("\u200B\n");
        break;
    }

    case LOOP_BREAK: {
        errornoln("\t`break`\n");
        errornoln("\u200B\n");
        errornoln("\tbreak can only used in a loop (eg. `while cond { ... }`) and it will jump out the loop\n");
        break;
    }

    case LOOP_CONTINUE: {
        errornoln("\t`continue`\n");
        errornoln("\u200B\n");
        errornoln("\tcontinue can only used in a loop (eg. `while cond { ... }`) and it will jump to beginning of the loop\n");
        break;
    }

    case FUNCTION_DEFINITION:
    case FUNCTION_ARGS:
    case FUNCTION_BLOCK: {
        errornoln("\t`function function_name() {} `\n");
        errornoln("\t`function function_name(arg, ...) {} `\n");
        errornoln("\u200B\n");
        break;
    }
    case FUNCTION_RETURN:
    case FUNCTION_RETURN_VALUE: {
        errornoln("\t`return;`\n");
        errornoln("\t`return exp;`\n");
        errornoln("\u200B\n");
        break;
    }
    case CTXT_STACK_BOTTOM_BASE:
    case CTXT_BGN:
    case CTXT_EXP: {
        errornoln("\tinvalid `expression`\n");
        errornoln("\u200B\n");
        break;
    }
    default: {
        warn("TODO add synatx for contextType: %s", getContextTypeStr(t));
        break;
    }
    }
}

void ArithmeticExpression::dia(const std::string& marker="") {
    if (g__log__level== 0) return;

    const char& c = m_arithmetic_expression[m_parse_pos];
    CharType type = getCharType(c);
    StateTable* table_item = &m_state_table[m_state][type];

    printnoln("{%s} @%d", marker.c_str(), m_parse_pos);

    int log_level = 1;
    if (g__log__level & log_level) {   // st
        __print(" #%d", log_level);
        __print(" [%s:%s + '%c'(CT=%d,AT=%d) => %s]",
                getStateStr(m_state_prev),
                getStateStr(m_state),
                c,
                type,
                table_item->action_type,
                getStateStr(table_item->new_state)
            );
        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 2;
    if (g__log__level & log_level) {   // opr, opd
        __print(" #%d", log_level);
        __print(" opd_stack="); m_opd_stack.dia(g__log__level);
        __print(" opr_stack="); m_opr_stack.dia(g__log__level);

        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 4;
    if (g__log__level & log_level) {
        __print(" #%d", log_level);
        __print(" cmc_stack="); m_fnargscnt_stack.dia(g__log__level);

        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 8;
    if (g__log__level & log_level) {
        __print(" #%d", log_level);
        __print(" m_ctxt_stack="); m_ctxt_stack.dia(g__log__level);
        __print(" m_expect_char_types = [");
        for (const auto& item : m_expect_char_types) {
            __print("'%s', ", getCharTypeStr(item));
        }
        __print("]");

        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 16;
    if (g__log__level & log_level) {  // idf
        __print(" #%d", log_level);
        __print(" m_idf_map");
        for (const auto& item : m_idf_map) {
            __print("[\"%s\"]={", item.first.c_str());
            for (const auto& item : item.second) {
                __print("%d:%g,", item.first, item.second);
            }
            __print("");
            __print("},");
        }
        if (!m_idf_map.empty()) {
            __print("");
        }

        __print(" m_idf_pre_defined_scoped_map={");
        for (const auto& item : m_idf_pre_defined_scoped_map) {
            __print("%s=%g,", item.first.c_str(), item.second);
        }
        __print("}");

        __print(" m_idf_outer_scope_reassigned_map={");
        for (const auto& item : m_idf_outer_scope_reassigned_map) {
            __print("%s=%g,", item.first.c_str(), item.second);
        }
        __print("}");

        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 32;
    if (g__log__level & log_level) {  // idf (scope_declared)
        __print(" #%d", log_level);
        __print(" m_idf_scope_declared");
        for (const auto& item : m_idf_scope_declared) {
            __print("[%d]={", item.first);
            for (const auto& item : item.second) {
                __print("%s:%d,", item.first.c_str(), item.second);
            }
            __print("");
            __print("},");
        }

        if (!m_idf_scope_declared.empty()) {
            __print("");
        }

        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 64;
    if (g__log__level & log_level) {  // if
        __print(" #%d", log_level);
        __print(" m_stmt_if_cond");
        for (const auto& item : m_stmt_if_cond) {
            __print("[%d] = [", item.first);
            for (IfCond x : item.second) {
                __print("(%d,%s,%d,%d), ", x.ukey, x.jz_label.c_str(), x.type,x.value);
            }
            __print("]");
        }

        __print(" m_stmt_while_cond");
        for (const auto& item : m_stmt_while_cond) {
            __print("[%d] = [", item.first);
            for (WhileCond x : item.second) {
                __print("(%d,%s,%s,%d), ", x.start_pos, x.start_label.c_str(), x.jz_label.c_str(), x.value);
            }
            __print("]");
        }

        __print(" m_stmt_loop_break_ed = %s", m_stmt_loop_break_ed? "true": "false");
        __print(" m_stmt_loop_break_wrapped_depth = %d", m_stmt_loop_break_wrapped_depth);

        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 128;
    if (g__log__level & log_level) { // fn
        __print(" #%d", log_level);
        __print(" m_function_declare_cur_name = %s", m_function_declare_cur_name.c_str());

        __print(" m_function_declare_map");
        for (const auto& item : m_function_declare_map) {
            __print("[\"%s\"]=", item.first.c_str());
            __print("(%d,%d,(", item.second.exec_begin, item.second.exec_end);
            for (const auto& item : item.second.args) {
                __print("%s,", item.c_str());
            }
            __print(")");
        }

        __print(" m_function_declare_pos2name_name");
        for (const auto& item : m_function_declare_exec_begin_name_map) {
            __print("[%d]=%s ", item.first, item.second.c_str());
        }

        __print(" m_function_declare_cur_argidfs = [");
        for (const auto& item : m_function_declare_cur_argidfs) {
            __print("\"%s\",", item.c_str());
        }
        __print("]");

        if (g__log__level < log_level*2) __print("\n");
    }

    log_level = 256;
    if (g__log__level & log_level) {
        __print(" #log_level");
        __print(" m_depth = %d", m_depth);
        __print(" m_stmt_count = %d", m_stmt_count);
        __print(" m_token_idx = %d", m_token_idx);

        __print(" m_id = \"%s\" m_id_spc_occurred = %s m_lp_count = %d m_lcb_count = %d (init:%d) m_state_prev = %s, m_state_next_certained = %s",
                m_id.c_str(),
                m_id_spc_occurred?"true":"false",
                m_lp_count,
                m_lcb_count,
                m_lcb_count_init,
                getStateStr(m_state_prev),
                getStateStr(m_state_next_certained)
            );

        __print(" m_mode_execute = %d", m_mode_execute);
        __print(" m_mode_instruct = %d", m_mode_instruct);

        if (m_return_value_ptr != NULL) {
            __print(" *m_return_value_ptr = (%d,%d,%s,%g,\"%s\")",
                    m_return_value_ptr->token_idx,
                    m_return_value_ptr->stmt_count,
                    getOpdTypeStr(m_return_value_ptr->type),
                    m_return_value_ptr->num,
                    m_return_value_ptr->str.c_str()
                );
        } else {
            __print(" m_return_value_ptr = NULL");
        }

        if (g__log__level < log_level*2) __print("\n");
    }

    __print("\n");
}

void ArithmeticExpression::appendToRpnExpression(std::string item) {
    // if (c == 'f') {
    //     m_rpn_expression.append( fni2fnn(m_opr_stack.top(-1)) );
    // } else {
    //     m_rpn_expression.push_back(c);
    // }
}

bool ArithmeticExpression::isOnTerminalState() const {
    return (
        ST_BGN == m_state
        || ST_NUM == m_state
        || ST_IDF == m_state
        || ST_RPS == m_state
        || ST_RCB == m_state
        || ST_STT == m_state
        );
}

bool ArithmeticExpression::isCharTypeExpected(CharType type) {
    // TODO: [2026-10-26] performance trick:
    // with 1) int "m_expect_char_type" instead of a vector "m_expect_char_types"
    // and with 2) each CT is equal to 2^N, and 3) make this function inline,
    // checking could be faster:
    // (type & m_expect_char_type) == 1

    std::vector<CharType>& v = m_expect_char_types;
    return std::find(v.begin(), v.end(), type) != v.end();
}

bool ArithmeticExpression::handle(char c)
{
    CharType type = getCharType(c);
    if ( CT_UPPER == type) {
        error("invalid char type, argument char='%c'", c);
        printErrorLocation();
        exit(E_INPUT_ERROR);
    }

    if (!m_expect_char_types.empty()) {
        if (!isCharTypeExpected(type)) {
            errornoln("%s expects [", getContextTypeStr(m_ctxt_stack.top()));
            for (const auto& item : m_expect_char_types) {
                __error("'%s', ", getCharTypeStr(item));
            }
            __error("\b ], while '%s' gotten\n", getCharTypeStr(type));
            printErrorLocation();
            syntax(m_ctxt_stack.top());
            exit(E_GRAMMAR);
        }
    }

    StateTable* table_item = &m_state_table[m_state][type];

    if (table_item->action_type != AT_NON) {
        dia("-:handle");
    }

    bool rc = handleAction(table_item->action_type, c);
    if ( rc ) {
        // update state only when action runs successfully
        m_state_prev = m_state;
        m_state = table_item->new_state;

        // certain-ty uncertained state
        if (m_state == ST_UNC) {
            if (m_state_next_certained != ST_UPPER) {
                m_state = m_state_next_certained;
                m_state_next_certained = ST_UPPER;
            } else {
                dia("handle[uncertained state]");
                error("uncertained state occurs");
                printErrorLocation();
                exit(E_DEV_ERROR);
            }
        }

        // lcb manual-switch
        else if (m_state == ST_LCB) {
            if (m_state_next_certained != ST_UPPER) {
                m_state = m_state_next_certained;
                m_state_next_certained = ST_UPPER;
            }
        }

        // rcb manual-switch
        else if (m_state == ST_RCB) {
            if (m_state_next_certained != ST_UPPER) {
                m_state = m_state_next_certained;
                m_state_next_certained = ST_UPPER;
            }
        }

        // st_stt
        else if (m_state == ST_STT) {
            // more chars left to process
            if (m_parse_pos < m_arithmetic_expression.size()-1) {
                m_state = ST_BGN;
            }
        }

        // comment
        else if (m_state == ST_OPR) {
            if (m_state_next_certained != ST_UPPER) {
                m_state = m_state_next_certained;
                m_state_next_certained = ST_UPPER;
            }
        }

        else {
            // nothing
        }
    }

    if (table_item->new_state != m_state) {
        print("after action_type:%d, state manual-switched %s -> %s", table_item->action_type, getStateStr(table_item->new_state), getStateStr(m_state));
    }

    return rc;
}

bool ArithmeticExpression::handleNON()
{
    return true;
}

void ArithmeticExpression::pushOpr(int v) {
    m_opr_stack.push({m_token_idx, m_stmt_count, v});
}

bool ArithmeticExpression::handleFLG(char flag)
{
    print("handing flags ...");
    if ( '-' == flag) {
        pushOpdNum(-1);
        pushOpr('*');
    }

    ContextType ctxt = m_ctxt_stack.top();
    print("ctxt: %s", getContextTypeStr(ctxt));

    if (ctxt == STMT_DECLARE_ASSIGN) {
        m_ctxt_stack.push(STMT_DECLARE_ASSIGN_VALUE);
        m_expect_char_types = {};
        return true;

    } else if (ctxt == STMT_IF_COND) {
        return true;

    } else if (ctxt == STMT_ELIF_COND) {
        return true;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
        return true;
    }

    return true;
}

double ArithmeticExpression::getIdfValue(const std::string& idf) {
    if (m_idf_map.find(idf) == m_idf_map.end()) {
        error("undefined id: \"%s\"", idf.c_str());
        printErrorLocation();
        exit(E_EVALUATE);
    }
    double v = NAN;
    std::unordered_map<int,double>& dv = m_idf_map[idf];
    int idf_key = m_depth + m_lcb_count;
    for (int i=idf_key; i>=0; --i) {
        if (dv.find(i) != dv.end()) { // found
            v = dv[i];
            print("found, idf:%s, i:%d, value:%g", idf.c_str(), i, v);
            return v;
        }
    }
    if (isnan(v)) {
        error("no value found for idf:%s, m_depth:%d, m_lcb_count:%d, idf_key:%d, check out m_idf_map please", idf.c_str(), m_depth, m_lcb_count, idf_key);
        printErrorLocation();
        exit(E_SHOULD_NOT_HAPPEN);
    }
    exit(E_SHOULD_NOT_HAPPEN);
}

void ArithmeticExpression::assignValueToIdf(const std::string& idf, double value, bool is_scope_declared) {
    if (idf.empty()) {
        error("assign statement lv: idf should not be empty string");
        printErrorLocation();
        exit(E_SYNTAX);
    }

    print("idf=%s, m_depth=%d, m_lcb_count=%d, value=%g, is_scope_declared=%d", idf.c_str(), m_depth, m_lcb_count, value, is_scope_declared);

    if (m_idf_map.find(idf) == m_idf_map.end()) {
        // not found, to init
        std::unordered_map<int,double> dv;
        dv[m_depth + m_lcb_count] = value;
        m_idf_map[idf] = dv;
    } else {
        bool assign_success = false;
        std::unordered_map<int,double>& dv = m_idf_map[idf];
        if (is_scope_declared) {           // for current and inner-scope
            dv[m_depth + m_lcb_count] = value;
            assign_success = true;

        } else {                // overwrite/re-use ancient scope if exists
            int scope = m_depth + m_lcb_count;
            for (int i=scope; i>=0; --i) {
                if (dv.find(i) != dv.end()) { // found
                    dv[i] = value;
                    assign_success = true;
                    if (i < scope) { // is outer scope
                        print("reassign: %s = %g, scope:%d", idf.c_str(), value, scope);
                        m_idf_outer_scope_reassigned_map[idf] = value; // always update
                    }
                    break;
                }
            }
        }

        if (!assign_success) {
            error("*DEV ERROR* no assign slot found to assign idf:%s=value:%g, should never happen", idf.c_str(), value);
            exit(E_DEV_ERROR);
        }
    }

    if (is_scope_declared) {           // for current and inner-scope(s)
        if (m_idf_scope_declared.find(m_depth + m_lcb_count) == m_idf_scope_declared.end()) { // scope has no idf scope-declared
            std::unordered_map<std::string,int> idf1map;
            idf1map[idf] = 1;
            m_idf_scope_declared[m_depth + m_lcb_count] = idf1map;

        } else {            // been scope-declared
            std::unordered_map<std::string,int>& idf1map = m_idf_scope_declared[m_depth + m_lcb_count];
            if (idf1map.find(idf) != idf1map.end()) {
                // for better debugging to separate functions arguments from scope declare
                if (m_idf_pre_defined_scoped_map.find(idf) != m_idf_pre_defined_scoped_map.end()) {
                    bool is_in_function_call = false;
                    int step = 0;
                    while (-1*step < m_ctxt_stack.count()-1) {
                        ContextType t = m_ctxt_stack.top(step);
                        if (t == FUNCTION_CALL) {
                            is_in_function_call = true;
                            break;
                        }
                        --step;
                    }
                    if (is_in_function_call) {
                        error("\"%s\" is a function argument marker, can not be re-scope-declared, m_depth:%d lcb:%d", idf.c_str(), m_depth, m_lcb_count);
                        printErrorLocation();
                        exit(E_GRAMMAR);
                    }
                }
                error("idf:\"%s\" has already been scope-declared in current m_depth:%d scope:%d", idf.c_str(), m_depth, m_lcb_count);
                printErrorLocation();
                error("in same scope, same-named idf can only be scope-declared once");
                exit(E_GRAMMAR);
            }
            idf1map[idf] = 1;
        }
    }
}

// void ArithmeticExpression::handleComment() {
//     ++m_parse_pos;              // now at second '/' of "//"

//     int size = m_arithmetic_expression.size();
//     while (m_parse_pos < size && m_arithmetic_expression[m_parse_pos] != '\n') {
//         ++m_parse_pos;
//     }
//     if (m_parse_pos < size) {   // '\n' encountered
//         m_state_next_certained = m_state_prev;
//     }
// }

bool ArithmeticExpression::handleOPR(char opr)
{
    dia("-:handleOPR:");

    m_state_next_certained = ST_UPPER;
    // state keep unchange

    print("m_state: %s, opr: %c, m_state_next_certained: %s", getStateStr(m_state), opr, getStateStr(m_state_next_certained));
    // prev state + '=' -> uncertained state, so refine here.
    if (opr == 'e' || opr == '/') {
        m_state_next_certained = ST_OPR;
    }

    ++m_token_idx;

    char top = m_opr_stack.top().v;
    while ( getPriority(top) >= getPriority(opr) && '(' != top ) {

        // NOTE: to support "right-associative ^", eg: 2^3^2, if both
        // opr and top are '^', do not calculate immediately.
        if (opr == top && opr == '^') break;

        // right-associative for !, do not calculate immediately, case: !!1
        if (opr == top && opr == '!') break;

        if (! calculate(top)) return false;

        // if calcute success, means cur opr consumed,
        // so pop, and go on to next opr.
        m_opr_stack.pop();
        top = m_opr_stack.top().v;
    }

    print("pushing operator:'%c', rpn:\"%s\"", opr, m_rpn_expression.c_str());
    pushOpr(opr);

    // STMT_DECLARE_ASSIGN_VALUE is a special case of CTXT_EXP
    ContextType ctxt = m_ctxt_stack.top();
    print("current ctxt:%s", getContextTypeStr(ctxt));

    if (ctxt == STMT_DECLARE_ASSIGN) {
        m_ctxt_stack.push(STMT_DECLARE_ASSIGN_VALUE);
        return true;

    } else if (ctxt == STMT_DECLARE_ASSIGN_VALUE) {
        return true;

    } else if (ctxt == FUNCTION_RETURN_VALUE) {
        return true;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));

        bool is_exp_context = (
            ctxt == CTXT_EXP
            || ctxt == STMT_DECLARE_ASSIGN_VALUE
            || ctxt == STMT_IF_COND
            || ctxt == STMT_WHILE_COND);

        if (!is_exp_context) {
            m_ctxt_stack.push(CTXT_EXP);

            // // if current context expect speicial exp context, do not push too
            // bool is_cur_context_expect_special_exp = (ctxt == STMT_IF);
            // if (! is_cur_context_expect_special_exp) {
            //     m_ctxt_stack.push(CTXT_EXP);
            // }

        }

        return true;
    }

    return true;
}

void ArithmeticExpression::printErrorLocation() {
    errornoln("\u200B\n");
    errornoln("`%.*s`\n", (int)(g__log__line_end - g__log__line_begin), g__log__line_begin);
    int pos = (int)(g__log__cur_pos - g__log__line_begin + 1);
    errornoln("%*s^\n", pos, ""); // for head added "'"
    errornoln("%*s%d\n", pos, "", pos);
    errornoln("\u200B\n");
}

void ArithmeticExpression::handleERR()
{
    dia("-:handleERR:");
    error("invalid syntax: pos=%d, c='%c', raw=\"%s\"",
          m_parse_pos,
          m_arithmetic_expression[m_parse_pos],
          m_arithmetic_expression.c_str());

    // TODO: [2026-10-17] support char: '\n'.
    printErrorLocation();

    // better readable error message
    errornoln("%s expects [", getStateStr(m_state));

    StateTable* l = m_state_table[m_state];
    for (int i=0; i<CT_UPPER; i++) {
        if (l[i].action_type != AT_ERR) {
            __error(" '%s',", getCharTypeStr((CharType)i));
        }
    }
    __error("\b ], while '%c' gotten\n", m_arithmetic_expression[m_parse_pos]);

    int step = 0;
    ContextType ctxt = m_ctxt_stack.top(step);
    while (ctxt == CTXT_EXP || ctxt == CTXT_BGN) {
        ctxt = m_ctxt_stack.top(--step);
    }
    syntax(ctxt);

    exit(E_SYNTAX);
}

bool ArithmeticExpression::handleNUM()
{
    ++m_token_idx;

    double int_val = 0;
    double dot_val = 0;

    // sucks for fetching size each time for operand
    int size = m_arithmetic_expression.size();
    bool dot_occurred = false;
    int dot_part_length = 0;

    // compose a number
    while ( m_parse_pos < size ) {
        char c = m_arithmetic_expression[m_parse_pos];
        if ( ! ('.' == c || (c >= '0' && c <= '9'))) {
            break;
        }
        if ( '.' == c && dot_occurred) {
            error("dot occurs again");
            return false;
        }
        // now, three combination:
        // 1: '.' == c && ! dot_occurred
        if ( '.' == c ) {
            dot_occurred = true;
            c = m_arithmetic_expression[++m_parse_pos];
            continue;
        }
        // 2: '.' != c || dot_occurred
        if ( dot_occurred ) {
            ++dot_part_length;
            dot_val = dot_val * 10 + c - '0';
        }
        // 3: '.' != c || ! dot_occurred
        else {
            int_val = int_val * 10 + c - '0';
        }
        c = m_arithmetic_expression[++m_parse_pos];
    }

    // give chance to 'parse' to process m_parse_pos correctly
    --m_parse_pos;

    if ( dot_occurred ) {
        dot_val *= pow(0.1, dot_part_length);
    }

    double num = int_val + dot_val;

    pushOpdNum(num);

    print("int part=\"%g\", dot part=\"%g\", dot occurred=\"%s\"",
          int_val, dot_val, dot_occurred ? "yes" : "no");

    ContextType ctxt = m_ctxt_stack.top();
    print("in context: %s", getContextTypeStr(ctxt));

    if (ctxt == STMT_DECLARE_ASSIGN) {
        m_ctxt_stack.push(STMT_DECLARE_ASSIGN_VALUE);
        m_expect_char_types = {};
        return true;

    } else if (ctxt == STMT_IF_COND) {
        // num is sufficient for if cond, so expect '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        return true;

    } else if (ctxt == STMT_ELIF_COND) {
        // num is sufficient for if cond, so expect '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        return true;

    } else if (ctxt == STMT_WHILE_COND) {
        // num is sufficient for if cond, so expect '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        return true;

    } else if (ctxt == FUNCTION_RETURN_VALUE) {
        // num is sufficient for return cond, so expect ';', exclude '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_EXM, CT_SPC, CT_SMC, CT_CMA, CT_RCB};
        return true;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
        return true;
    }

    error("should not come here");
    printErrorLocation();
    exit(E_DEV_ERROR);
    return false;
}

bool ArithmeticExpression::handleLPS()
{
    ++m_token_idx;
    ++m_lp_count;               // *always*

    if (m_id_spc_occurred) {
        m_id_spc_occurred = false;
    }

    // check context first
    ContextType ctxt = m_ctxt_stack.top();
    print("in context: %s", getContextTypeStr(ctxt));

    if (ctxt == CTXT_BGN ||
        ctxt == CTXT_EXP ||
        ctxt == STMT_DECLARE_ASSIGN_VALUE ||
        ctxt == STMT_IF_COND ||
        ctxt == STMT_IF_BLOCK ||
        ctxt == STMT_ELIF_COND ||
        ctxt == STMT_ELIF_BLOCK ||
        ctxt == STMT_ELSE_BLOCK ||
        ctxt == PURE_BLOCK ||
        ctxt == FUNCTION_RETURN_VALUE
        ) {

        if (ctxt == STMT_IF_COND || ctxt == STMT_ELIF_COND || ctxt == STMT_WHILE_COND) {
            m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        } else if (ctxt == FUNCTION_RETURN_VALUE) {
            m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC, CT_SMC};
        } else {
        }

        // NOTE: We need check wether current '(' is a function call openning parentheses
        // or expr grouping parentheses but now, can not tell "a+(...)" from
        // "+a(...)" coz we have not record the sequence/order info across
        // opd and opr.
        //
        // we need an token index bind to opd and opr, assume str begin
        // index is 4, we get:
        //
        // str                opd stack opr stack
        // s1: "... a+(...)" [<4,a>]    [<5,+>, <6,(>]
        // s2: "... +a(...)" [<5,a>]    [<4,+>, <6,(>]
        //
        // now, opr is <6,(>, we can check where opd_stack.top().index == opr.index-1 or not,
        // if yes, opr is a function call opening parentheses, else, is exp grouping parentheses

        // to check role of current '(', grouping or function call opening parentheses, we have to rely on top opd.
        Opd opd = m_opd_stack.top();

        if (_isbase(opd)) {
            pushOpr('(');
            return true;

        } else if (_isidf(opd)) { // 'idf?('

            // function call left/opening-ps
            bool is_fnc_lps = (opd.token_idx == m_token_idx-1); // prev-token
            print("is_fnc_lps = %d", is_fnc_lps);

            if (is_fnc_lps) { // 'idf(' => treat as 'fnn('
                std::string idf = opd.str;

                if (m_function_declare_map.find(idf) != m_function_declare_map.end()) {
                    int exec_begin = m_function_declare_map[idf].exec_begin;
                    pushOpr(exec_begin); // uniq
                    pushOpr('F'); // self-defined function

                    // TODO, use m_function_declare_call_args_count_stack directly, comma can't tell 0 argument and 1 argument
                    m_fnargscnt_stack.push(0);

                    m_opd_stack.pop(); // pop idf opd after been registered in to opr stack

                    dia("handleLPS: F");
                    return true;

                } else {// built-in function
                    int fni = fnn2fni(idf);
                    if (fni == FNN_UPPER) {
                        error("fni should never be equal to FNN_UPPER, fni=%d, idf=%s", fni, idf.c_str());
                        return false;
                    }

                    pushOpr(fni);
                    pushOpr('f'); // built-in function, means function left parenthesis

                    // NOTE: always record fnargscnt's comma count when fn gotten
                    m_fnargscnt_stack.push(0);

                    m_opd_stack.pop(); // pop idf opd after been registered in to opr stack

                    return true;
                }
            } else {                // 'idf other_token_between (', just treat '(' as normal opr
                pushOpr('(');
                return true;
            }

        } else if (_isnum(opd)) {
            // treat '(' as grouping, has nothing to with '_isn' // or not,
            // '_isn' here is fit "else if" control flow
            pushOpr('(');
            return true;

        }  else if (_isstr(opd)) {
            print("TODO");
            exit(0);

        } else {
            print("TODO");
            exit(0);
        }

    } else if (ctxt == STMT_DECLARE_ASSIGN) {
        pushOpr('(');
        m_ctxt_stack.push(STMT_DECLARE_ASSIGN_VALUE);
        m_expect_char_types = {};
        return true;

    } else if (ctxt == STMT_IF) { // 'if('
        m_ctxt_stack.push(STMT_IF_COND); // STMT_IF_COND is a special case of CTXT_EXP
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_EXM, CT_SPC}; // 'if(COND'
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        return true;

    } else if (ctxt == STMT_ELIF) { // 'elif('
        checkFollowingIforElif();

        m_ctxt_stack.push(STMT_ELIF_COND); // STMT_ELIF_COND is a special case of CTXT_EXP
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_EXM, CT_SPC}; // 'elif(COND'
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        return true;

    } else if (ctxt == STMT_WHILE) { // 'while('
        m_ctxt_stack.push(STMT_WHILE_COND); // STMT_IF_COND is a special case of CTXT_EXP
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_EXM, CT_SPC}; // 'while(COND'
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        return true;

    } else if (ctxt == FUNCTION_DEFINITION) {
        if (m_function_declare_cur_name == "") {
            error("no function name found after keyword \"function\"");
            printErrorLocation();
            exit(E_GRAMMAR);
        }
        m_ctxt_stack.push(FUNCTION_ARGS);
        m_expect_char_types = { CT_ALP, CT_RP, CT_SPC };
        return true;

    } else if (ctxt == FUNCTION_RETURN) { // 'return('
        m_ctxt_stack.push(FUNCTION_RETURN_VALUE); // FUNCTION_RETURN_VALUE is a special case of CTXT_EXP
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_EXM, CT_SPC}; // 'return(...'
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        return true;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
        return true;
    }

    error("should not come here");
    printErrorLocation();
    exit(E_DEV_ERROR);
    return false;
}

bool ArithmeticExpression::handleRPS()
{
    ++m_token_idx;
    --m_lp_count;               // always

    if ( m_lp_count < 0 ) {
        error("exists extra right parenthesis");
        return false;
    }

    if (m_ctxt_stack.top() == FUNCTION_ARGS) {
        // // TODO: use opd
        // if (m_id != "") {
        //     m_function_declare_cur_argidfs.push_back(m_id);
        // }
        // m_id = "";
        m_expect_char_types = { CT_LCB, CT_SPC };
        m_state_next_certained = ST_RPS;
        return true;

    } else {
        m_state_next_certained = ST_BGN;
    }

    if (m_state == ST_IDF) {
        if (m_id_spc_occurred) m_id_spc_occurred = false;

        // already replace by opd stack
        // if (!m_id.empty()) {
        //     if (!pushOpdIdfValue(m_id)) return false;
        //     m_id = ""; // reset after consumed
        // }
    }

    // pop till '(' or 'f'
    int top;
    while ( ! m_opr_stack.empty() && (top = m_opr_stack.top().v) != LOWEST_PRIO_OP) {
        dia("-:handleRPS loop");
        if (top == '(') {
            // done for whole, (...), so pop '('
            Opr x = m_opr_stack.pop();
            print("pop <%d '%c'> in while loop", x.v, x.v);
            break;
        }

        if (top == 'f' || top == 'F') {
            {
                Opr x = m_opr_stack.top();
                if (x.token_idx == m_token_idx-1) { // fnn(), no args
                } else {
                    m_fnargscnt_stack.push(m_fnargscnt_stack.pop()+1); // calculate will use this data
                }
            }

            // NOTE: always calculate whole function when 'f' met.
            if (! calculate(top)) return false;

            m_fnargscnt_stack.pop(); // pop after consumed

            // NOTE: 'f' already pop-ed in calculate(...), and due
            // to whole function: [fni, 'f', ..., ')'] have been processed,
            // so 1) pop 'f', fni, 2) break the loop immediately
            // that's meet the expection of handleRPS, coz
            // the right parenthesis handled is the closing parenthesis of
            // function if opr is 'f'.
            m_opr_stack.pop(); // 'f', 'F'
            m_opr_stack.pop(); // fni, exec_begin

            break;
        } else {
            if (! calculate(top)) return false;
            // NOTE: if calculate success, means the top opr been consumed,
            // so pop it. and go on to next opr
            Opr x = m_opr_stack.pop();
            print("pop opr:<%d '%c'> after calculate", x.v, x.v);
        }

        dia("handleRPS:+ loop");
    }

    // DO NOT save this operator:')' into stack
    return true;
}

std::string ArithmeticExpression::nextToken(int start_pos) {
    print("start_pos: %d char: '%c'", start_pos, m_arithmetic_expression[start_pos]);

    int i = start_pos < 0? m_parse_pos+1: start_pos;
    int size = m_arithmetic_expression.size();

    // skip space(s)
    while (i<size) { if (m_arithmetic_expression[i] != ' ') break; ++i;}

    if (i==size) {
        print("all input consumed");
        return "";
    }

    print("after skip whitespace, i: %d, char: '%c'", i, m_arithmetic_expression[i]);

    char c = m_arithmetic_expression[i];
    switch(getCharType(c)) {
    case CT_ALP: {              // alpha(s) => idf
        std::string token;
        while (i<size && getCharType(c) == CT_ALP) {
            token.push_back(c);
            c = m_arithmetic_expression[++i];
        }
        return token;
    }
    case CT_SEQ: {
        bool hasAtLeastTwoSymbolEqual = (i+1) < m_arithmetic_expression.size() && m_arithmetic_expression[i+1] == '=';
        if (hasAtLeastTwoSymbolEqual) {
            return "==";
        } else {
            return "=";
        }
    }
    case CT_CLN: { // now, due to only used for :=, so no need parse next chars
        return ":";
    }
    case CT_LP: {
        return "(";
    }
    default:
        print("TODO to support char type:%s", getCharTypeStr(getCharType(c)));
        return "";
    }
}

char ArithmeticExpression::nextChar(bool skipWhitespace) {
    int i = m_parse_pos;
    while(++i < m_arithmetic_expression.size()) {
        if (!skipWhitespace) return m_arithmetic_expression[i];
        if (getCharType(m_arithmetic_expression[i]) != CT_SPC)
            return m_arithmetic_expression[i];
    }
    return '\0';
}

bool ArithmeticExpression::handleALP(char _c)
{
    ++m_token_idx;

    // TODO: [2026-10-10] parse like handleNUM to ignore m_id_spc_occurred.

    // process m_id_spc_occurred firstly
    do {
        if (m_id_spc_occurred) {
            // avoid `idf idf`, but allow following cases:
            ContextType ctxt = m_ctxt_stack.top();
            if (ctxt == FUNCTION_DEFINITION) { // `function fnn`
                break;
            } else if (ctxt == STMT_IF || ctxt == STMT_IF_COND) { // `if var`
                break;
            } else if (ctxt == STMT_ELIF || ctxt == STMT_ELIF_COND) { // `elif var`
                break;
            } else if (ctxt == STMT_WHILE || ctxt == STMT_WHILE_COND) { // `while var`
                break;
            } else if (ctxt == FUNCTION_RETURN || ctxt == FUNCTION_RETURN_VALUE) { // `return var`
                break;
            } else {
            }

            Opd opd = m_opd_stack.top();
            if (opd.type == OPD_IDF && opd.token_idx == m_token_idx-1) {
                error("space not allowed between alphas, current ctxt:%s, m_id:%s, m_id_spc_occurred: %d", getContextTypeStr(ctxt), m_id.c_str(), m_id_spc_occurred);
                printErrorLocation();
                exit(E_SYNTAX);
            }
        }
    } while (0);

    if (m_id_spc_occurred)
        m_id_spc_occurred = false;

    // TODO: use idf instead of m_id
    m_id = "";

    ////////////////////////////////////////////////////////////////

    // get token: "idf"
    // TODO: maybe we will remove m_id, coz idf now saved in Opd, can access anyway.

    char c;
    int size = m_arithmetic_expression.size();
    while ( m_parse_pos < size ) {
        c = m_arithmetic_expression[m_parse_pos];
        // TODO: to support '_'
        if (!(getCharType(c) == CT_ALP || (c >= '0' && c <= '9'))) {
            break;
        }
        m_id.push_back(c);
        print("m_id:%s c=%c", m_id.c_str(), c);
        ++m_parse_pos;
    }

    // make m_parse_pos points to last char of idf, so ++m_parse_pos in
    // parse function will get right char right on to current idf
    if (m_id != "") {
        --m_parse_pos;
    }

    // PATTERN: context + expects (token aka. chars) -> context
    // context could be stack
    // example:
    //
    // if a {           // push : [if cond]
    //     if b {       // push : [if cond, if block]
    //     }            // pop  : [if cond]
    // }                // pop  : []

    dia("-:handleALP:.h1");

    ContextType ctxt = m_ctxt_stack.top();
    print("ctxt: %s, m_id: \"%s\"", getContextTypeStr(ctxt), m_id.c_str());

    if (ctxt == CTXT_BGN || ctxt == STMT_IF_BLOCK || ctxt == STMT_ELIF_BLOCK || ctxt == STMT_ELSE_BLOCK || ctxt == STMT_WHILE_BLOCK || ctxt == PURE_BLOCK) {
        if (m_id == "if") {     // keyword
            // ensure is start of current statement
            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`if` supposed to be at very begin of one statement");
                printErrorLocation();
                syntax(STMT_IF);
                exit(E_GRAMMAR);
            }

            m_ctxt_stack.push(STMT_IF);
            m_expect_char_types = {CT_LP, CT_SPC}; // 'if(' or 'if '
            m_state_next_certained = ST_BGN; // can get any chars to compose exp
            return true;

        } else if (m_id == "elif") { // keyword
            // ensure is start of current statement
            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`else` supposed to be at very begin of one statement");
                printErrorLocation();
                syntax(STMT_ELIF);
                exit(E_GRAMMAR);
            }

            m_ctxt_stack.push(STMT_ELIF);
            m_expect_char_types = {CT_LP, CT_SPC}; // 'elif(' or 'elif '
            m_state_next_certained = ST_BGN; // can get any chars to compose exp
            return true;

        } else if (m_id == "else") { // keyword
            // NOTE: following-"if"-or-"elif"-checking is done in handleRPS
            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`else` supposed to be at very begin of one statement");
                printErrorLocation();
                syntax(STMT_ELSE);
                exit(E_GRAMMAR);
            }

            m_ctxt_stack.push(STMT_ELSE);
            m_expect_char_types = {CT_LCB, CT_SPC};

            return true;

        } else if (m_id == "while") { // keyword
            // ensure is start of current statement
            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`while` supposed to be at very begin of one statement");
                printErrorLocation();
                exit(E_GRAMMAR);
            }

            m_ctxt_stack.push(STMT_WHILE);
            m_expect_char_types = {CT_LP, CT_SPC}; // 'while(' or 'while '
            m_state_next_certained = ST_BGN; // can get any chars to compose exp

            if (m_stmt_while_cond.find(m_lcb_count) == m_stmt_while_cond.end()) {
                m_stmt_while_cond[m_lcb_count] = {};
            }

            std::vector<WhileCond>& while_conds = m_stmt_while_cond[m_lcb_count];
            // pre-one char before 'while', so for future, continue/break of while block,
            // ++m_parse_pos would points to w of 'while' correctly.
            // m_parse_pos - 5 <== (m_parse_pos + 1)'e+1' - 5(w) - 1 (w-1)
            int while_start_pos = m_parse_pos - 5;
            bool is_same_while = false;

            if (while_conds.size() == 0) {
                is_same_while = false;
            } else {
                WhileCond tailing_cond = while_conds[while_conds.size()-1];
                is_same_while = tailing_cond.start_pos == while_start_pos;
            }
            print("is_same_while:%d", is_same_while);

            // we will go back to while head for next while turn, so it the tailing cond is old
            // one, do nothing, else, record it
            if (!is_same_while) {
                int start_label_no = while_start_pos>0?while_start_pos: 0;
                std::string start_label = std::string("WHILE_")+std::to_string(start_label_no);
                std::string jz_label = std::string("WHILE_END_")+std::to_string(start_label_no);
                while_conds.push_back({while_start_pos, start_label, jz_label, 0});
                instruct((start_label+':').c_str(), "");
            } else {
                print("while: we are back here: while_start_pos:%d", while_start_pos);
            }

            return true;

        } else if (m_id == "break") { // keyword
            // break rule:
            // - can only be *right* or *deep* in loop block
            // - can only be wrapped by if/elif/else/pure block

            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`break` supposed to be at very begin of one statement");
                printErrorLocation();
                syntax(LOOP_BREAK);
                exit(E_GRAMMAR);
            }

            // check break rule
            m_stmt_loop_break_wrapped_depth = 0;

            int step = 0;
            ContextType _t = m_ctxt_stack.top();
            while (_t != CTXT_STACK_BOTTOM_BASE && ( _t != STMT_WHILE_BLOCK )) {
                print("checking loop ctxt: %s @top(%d)", getContextTypeStr(_t), step);

                if (_t == FUNCTION_BLOCK) {
                    error("`break` can only be *right* or *deep* in loop block, while used in function block without wrapped with loop");
                    printErrorLocation();
                    syntax(LOOP_BREAK);
                    exit(E_GRAMMAR);
                }

                // Q: how can i find the which '}' is the ending curly brace of loop block in which current break is located?
                // A: given following condition:
                //
                // - synatx of if/elif/else block must be wrapped with '{''}'
                // - all blocks have been record in m_ctxt_stack
                // - *currently, pure block not record in ctxt stack yet, could cause make depth wrong, and total ruin the program*
                //
                // from the code respect:
                // 0 = right in loop block, break with nothing wrapped
                // 1..N = deep in loop block, break wrapped by '{}', for examples:
                //
                // 0: while 1 { break; }
                // 1: while 1 { if 1 { break; } }
                // 1: while 1 { if 0 { } else { break; } }}
                // 1: while 1 { if 0 { } elif 1 { break; } else {} }
                //
                // as we can see, if break is in `elif`, `else` block, due to block content depth
                // of `elif`, `else` is same as that of `if`, and `elif`, `else` always pre-ed
                // by `if` statement, so just count how many `if` in ctxt stack is enough.
                //
                // for a more deep example:
                // `while 1 { if 0 { } elif 1 { if 1 { break; } } else {} }`
                // there are two `if`, so depth is 2.
                if (_t == STMT_IF || _t == PURE_BLOCK) {
                    ++m_stmt_loop_break_wrapped_depth;
                }
                _t = m_ctxt_stack.top(--step);
            }

            if (_t == CTXT_STACK_BOTTOM_BASE) {
                error("`break` can only be *right* or *deep* in loop block, while no loop block found");
                printErrorLocation();
                syntax(LOOP_BREAK);
                exit(E_GRAMMAR);
            }

            print("loop block found: %s", getContextTypeStr(_t));

            if (g__log__mode_instruct_dia) { instruct("", ""); }

            // rule met, ok
            m_stmt_loop_break_ed = false; // always reset before loop been consumed
            m_ctxt_stack.push(LOOP_BREAK);
            m_expect_char_types = {CT_SPC, CT_SMC, CT_RCB}; // 'break ', 'break;', 'break}'
            m_state_next_certained = ST_IDF; // need nothing

            return true;

        } else if (m_id == "continue") { // keyword
            // continue rule:
            // - can only be *right* or *deep* in loop block
            // - can only be wrapped by if/elif/else/pure block

            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`continue` supposed to be at very begin of one statement");
                printErrorLocation();
                syntax(LOOP_BREAK);
                exit(E_GRAMMAR);
            }

            // check continue rule
            m_stmt_loop_continue_wrapped_depth = 0;

            int step = 0;
            ContextType _t = m_ctxt_stack.top();
            while (_t != CTXT_STACK_BOTTOM_BASE && ( _t != STMT_WHILE_BLOCK )) {
                print("checking loop ctxt: %s @top(%d)", getContextTypeStr(_t), step);

                if (_t == FUNCTION_BLOCK) {
                    error("`continue` can only be *right* or *deep* in loop block, while used in function block without wrapped with loop");
                    printErrorLocation();
                    syntax(LOOP_BREAK);
                    exit(E_GRAMMAR);
                }
                if (_t == STMT_IF || _t == PURE_BLOCK) {
                    ++m_stmt_loop_continue_wrapped_depth;
                }
                _t = m_ctxt_stack.top(--step);
            }

            if (_t == CTXT_STACK_BOTTOM_BASE) {
                error("`continue` can only be *right* or *deep* in loop block, while no loop block found");
                printErrorLocation();
                syntax(LOOP_BREAK);
                exit(E_GRAMMAR);
            }

            print("loop block found: %s", getContextTypeStr(_t));

            if (g__log__mode_instruct_dia) { instruct("", ""); }

            // rule met, ok
            m_ctxt_stack.push(LOOP_CONTINUE);
            m_expect_char_types = {CT_SPC, CT_SMC, CT_RCB}; // 'continue ', 'continue;', 'continue}'
            m_state_next_certained = ST_IDF; // need nothing

            return true;

        } else if (m_id == "function") { // keyword
            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`function` supposed to be at very begin of one statement");
                printErrorLocation();
                syntax(STMT_ELSE);
                exit(E_GRAMMAR);
            }

            m_ctxt_stack.push(FUNCTION_DEFINITION);
            // because we alreay parse whole following chars to compose token,
            // so now next char can be anything except alpha. parser will process
            // 2 cases:
            // 1) ' ' => handleSPC,
            // 2) other char => handler
            // so for next handler, they can expects CT_ALP and go on process.
            // TODO: support _fnn002 '_' and '0-9'
            m_expect_char_types = {CT_ALP, CT_SPC};
            m_state_next_certained = ST_BGN;
            return true;

        } else if (m_id == "return") { // keyword
            // ensure is start of current statement
            Opd top_opd = m_opd_stack.top();
            Opr top_opr = m_opr_stack.top();

            if ((top_opd.stmt_count == m_stmt_count && top_opd.type != OPD_STACK_BOTTOM_BASE) ||
                (top_opr.stmt_count == m_stmt_count && top_opr.v != LOWEST_PRIO_OP)) {
                error("`return` supposed to be at very begin of one statement");
                printErrorLocation();
                syntax(FUNCTION_RETURN);
                exit(E_GRAMMAR);
            }

            m_return_stmt_exists = true;
            m_ctxt_stack.push(FUNCTION_RETURN);
            // TODO: how about `return}`, maybe against st_state transition
            m_expect_char_types = {CT_LP, CT_SPC, CT_SMC, CT_RCB}; // 'return(' or 'return ' or 'return;' or '{return}'
            m_state_next_certained = ST_BGN; // can get any chars to compose exp
            return true;

        } else { // fnn or var or assign-left-var, undetermined, just push idf for later use
            _handleidf(m_id);
            return true;
        }

    } else if (ctxt == CTXT_EXP) { // fnn or var
        // TODO: firstly, to check whether m_id is keywords or what
        if (m_id == "function") {
            error("keyword `function` only be at very begin of statement");
            printErrorLocation();
            syntax(FUNCTION_DEFINITION);
            exit(E_GRAMMAR);
        }

        _handleidf(m_id);
        return true;

    } else if (ctxt == STMT_IF_COND) { // STMT_IF_COND is a special case of CTXT_EXP

        // TODO: due to now we are in exp context, use pushOpdIdfValue(m_id) instead of
        // pushOpdIdf(m_id) directly for faster error-checking and performance
        // pushOpdIdfValue(m_id);
        //
        // could not process case y=x(3);
        // `x` can not be treat as var directly, coz `x` is a function since it follows '('
        // so we need a function to look ahead to determine the next token is '(' or not.
        // if is '(', then treat as fnn (and we can *push into opr stack* immediately),
        // else treat x as var (opd) and use pushOpdIdfValue.

        // TODO: later, if next non-spc char is '(', treat as opr directly and in '('-handler,
        // check top opr's token_idx to determine '(' is fnc_olp or grouping

        // TODO: m_id here can not be following keywords:
        // if elif else function

        _handleidf(m_id);
        // alpha is sufficient for if cond, so expect '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        return true;

    } else if (ctxt == STMT_ELIF_COND) { // STMT_ELIF_COND is a special case of CTXT_EXP
        _handleidf(m_id);
        // alpha is sufficient for if cond, so expect '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        return true;

    } else if (ctxt == STMT_ELIF_BLOCK) { // STMT_IF_COND is a special case of CTXT_EXP
        _handleidf(m_id);
        return true;

    } else if (ctxt == STMT_ELSE_BLOCK) { // STMT_IF_COND is a special case of CTXT_EXP
        _handleidf(m_id);
        return true;

    } else if (ctxt == STMT_WHILE_COND) { // a special case of CTXT_EXP
        _handleidf(m_id);
        // alpha is sufficient for if cond, so expect '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        return true;

    } else if (ctxt == STMT_WHILE_BLOCK) { // exclude '{'
        _handleidf(m_id);
        return true;

    } else if (ctxt == FUNCTION_DEFINITION) { // function FNN
        m_function_declare_cur_name = m_id;
        m_expect_char_types = { CT_LP, CT_SPC };
        instruct("fn", m_function_declare_cur_name.c_str());
        return true;

    } else if (ctxt == FUNCTION_ARGS) {                // function name(ARG or function name(arg, ARG
        m_expect_char_types = { CT_CMA, CT_RP, CT_SPC };
        // TODO: replace m_id with current idf
        m_function_declare_cur_argidfs.push_back(m_id);
        return true;

    } else if (ctxt == STMT_DECLARE_ASSIGN) {
        _handleidf(m_id);
        m_ctxt_stack.push(STMT_DECLARE_ASSIGN_VALUE);
        m_expect_char_types = {};
        return true;

    } else if (ctxt == STMT_DECLARE_ASSIGN_VALUE) {
        _handleidf(m_id);
        return true;

    } else if (ctxt == FUNCTION_RETURN_VALUE) { // exclude '{'
        _handleidf(m_id);
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_EXM, CT_SPC, CT_SMC, CT_CMA, CT_RCB};
        return true;

    } else if (ctxt == FUNCTION_BLOCK) { // exclude '{'
        _handleidf(m_id);
        return true;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
        return true;
    }

    error("should not come here");
    printErrorLocation();
    exit(E_DEV_ERROR);
    return false;
}

void ArithmeticExpression::_handleidf(std::string& idf) {
    std::string tkn = nextToken(m_parse_pos+1);
    if (tkn == "(") {     // fnn
        pushOpdIdf(idf, false);
    } else if (tkn == "=") {     // assign
        // FIXME: [2026-11-02] buggy, could be '==', use nexttoken for futher checking
        pushOpdIdf(idf, false);
    } else if (tkn == ":") {     // scope assign
        pushOpdIdf(idf, false);
    } else if (tkn == "==") {     // eq, idf must have value, so use value directly
        pushOpdIdfValue(idf);
    } else {                   // var
        pushOpdIdfValue(idf);
    }
}

bool ArithmeticExpression::handleSPC() {
    // make next state certained on pre-state as ST_IDF
    if (m_state == ST_IDF) {
        Opd top = m_opd_stack.top();
        if (_isidf(top) && (top.str == "if" || top.str == "elif" || top.str == "else" || top.str == "function") ) {
            m_state_next_certained = ST_BGN;
        } else {
            m_id_spc_occurred = true; // TODO: bind to idf
            m_state_next_certained = ST_IDF;
        }
    }

    ContextType ctxt = m_ctxt_stack.top();
    print("ctxt: %s", getContextTypeStr(ctxt));

    if (ctxt == STMT_DECLARE_ASSIGN) {
        m_ctxt_stack.push(STMT_DECLARE_ASSIGN_VALUE);
        m_expect_char_types = {};
        goto handleSPC_common;

    } else if (ctxt == STMT_IF) {
        m_ctxt_stack.push(STMT_IF_COND); // STMT_IF_COND is a special case of CTXT_EXP
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_EXM, CT_SPC}; // 'if COND'
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        goto handleSPC_common;

    } else if (ctxt == STMT_ELIF) {
        checkFollowingIforElif();

        m_ctxt_stack.push(STMT_ELIF_COND); // STMT_ELIF_COND is a special case of CTXT_EXP
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_EXM, CT_SPC}; // 'elif COND'
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        goto handleSPC_common;

    } else if (ctxt == STMT_IF_COND) {
        // always treat '{' as candiate. worst case is 'if {' which will be catched and treated as error
        // by st transition.
        // always treat ')' as candiate, to closing openning '('. worst case is 'if whatever_no_lp )'
        // which will be guranteed by st transition.
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        goto handleSPC_common;

    } else if (ctxt == STMT_ELIF_COND) {
        // always treat '{' as candiate. worst case is 'if {' which will be catched and treated as error
        // by st transition.
        // always treat ')' as candiate, to closing openning '('. worst case is 'if whatever_no_lp )'
        // which will be guranteed by st transition.
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        goto handleSPC_common;

    } else if (ctxt == STMT_WHILE) {
        m_ctxt_stack.push(STMT_WHILE_COND); // STMT_WHILE_COND is a special case of CTXT_EXP
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_EXM, CT_SPC}; // 'while COND'
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        goto handleSPC_common;

    } else if (ctxt == STMT_WHILE_COND) {
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LCB, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_CMA, CT_EXM, CT_SPC };
        goto handleSPC_common;

    } else if (ctxt == LOOP_BREAK) {
        goto handleSPC_common;

    } else if (ctxt == LOOP_CONTINUE) {
        goto handleSPC_common;

    } else if (ctxt == FUNCTION_RETURN) {
        m_ctxt_stack.push(FUNCTION_RETURN_VALUE); // FUNCTION_RETURN_VALUE is a special case of CTXT_EXP
        // 'return exp' or 'return ;', exclude '{'
        m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_RP, CT_OP, CT_SEQ, CT_AMP, CT_VBR, CT_EXM, CT_SPC, CT_SMC, CT_CMA, CT_RCB};
        m_state_next_certained = ST_BGN; // can get any chars to compose exp
        goto handleSPC_common;

    } else if (ctxt == FUNCTION_RETURN_VALUE) {
        goto handleSPC_common;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
        goto handleSPC_common;
    }

handleSPC_common: {
        int size = m_arithmetic_expression.size();
        while (m_parse_pos<size) {
            if (m_arithmetic_expression[++m_parse_pos] == ' ');
            else break;
        }
        if (m_parse_pos != size) {
            --m_parse_pos;      // leave non-space char untouched
        }
        return true;
    }

    error("should not come here");
    printErrorLocation();
    exit(E_DEV_ERROR);
    return false;
}

bool ArithmeticExpression::handleCMA() {
    ++m_token_idx;

    if (m_id_spc_occurred) m_id_spc_occurred = false;

    ContextType ctxt = m_ctxt_stack.top();

    if (ctxt == FUNCTION_ARGS) {
        m_expect_char_types = { CT_ALP, CT_SPC };
        return true;
    }

    int top;
    while (!m_opr_stack.empty() && (top = m_opr_stack.top().v) != LOWEST_PRIO_OP) {
        if (top == 'f' || top == 'F') {
            break;
        }
        dia("-:handleCMA");
        if(!calculate(top)) return false;
        dia("handleCMA:+");
        m_opr_stack.pop();
    }
    if (m_opr_stack.empty()) {
        error("invalid use of comma, comma can only be used as function argument separator");
        handleERR();
        exit(E_SYNTAX);
    }

    if (m_fnargscnt_stack.empty()) {
        error("comma can only be used as function argumet separator");
        return false;
    }
    m_fnargscnt_stack.push(m_fnargscnt_stack.pop() + 1);

    return true;
}

bool ArithmeticExpression::handleSMC() {
    ++m_stmt_count;

    print("TODO: should consume everything.");
    dia("-:handleSMC");

    if (m_lp_count > 0) {
        error("';' not allowed inside ()");
        handleERR();
        exit(E_SYNTAX);
    }

    dia("-:handleSMC:+1");

    ContextType ctxt = m_ctxt_stack.top();
    print("ctxt: %s", getContextTypeStr(ctxt));

    // we can check very firstly, for cases that should not happend
    switch(ctxt) {
    case STMT_DECLARE_ASSIGN:
        error("invalid assign statement. syntax: \"idf = ...;\"");
        printErrorLocation();
        exit(E_GRAMMAR);

    case STMT_IF_COND:
        error("invalid syntax: \"if exp ;\", should never come here, ';' should not be in m_expect_char_types under context: STMT_IF_COND");
        printErrorLocation();
        exit(E_SYNTAX);

    case STMT_ELIF_COND:
        error("invalid syntax: \"elif exp ;\", should never come here, ';' should not be in m_expect_char_types under context: STMT_ELIF_COND");
        printErrorLocation();
        exit(E_SYNTAX);

    case STMT_WHILE_COND:
        error("invalid syntax: \"while exp ;\", should never come here, ';' should not be in m_expect_char_types under context: STMT_WHILE_COND");
        printErrorLocation();
        exit(E_SYNTAX);

        // more

    default:
        print("ignore first-checking context type: %s", getContextTypeStr(ctxt));
        break;
    }

    // prepare opd

    int top;
    while (!m_opr_stack.empty() && (top = m_opr_stack.top().v) != LOWEST_PRIO_OP) {
        if (!calculate(top)) return false;
        m_opr_stack.pop();
        if (m_ctxt_stack.top() == CTXT_EXP) {
            m_ctxt_stack.pop();
        }
    }

    // clean extra CTXT_EXP if exits
    ContextType _t = m_ctxt_stack.top();
    while (_t != CTXT_STACK_BOTTOM_BASE && _t == CTXT_EXP) {
        m_ctxt_stack.pop();
        _t = m_ctxt_stack.top();
    }

    assert(m_ctxt_stack.top() != CTXT_EXP);

    dia("handleSMC: after opr ops");

    ctxt = m_ctxt_stack.top();

    // TODO: remove check here, already done at beginning
    if (ctxt == STMT_DECLARE_ASSIGN) {
        error("STMT_DECLARE_ASSIGN can not be terminal context type for a statement (marked';')");
        printErrorLocation();
        exit(E_GRAMMAR);

    } else if (ctxt == STMT_DECLARE_ASSIGN_VALUE) {
        // at least two opd need
        if (m_opd_stack.count() < 3) {
            error("two opds need to form a assign statement, while %d gotten", m_opd_stack.count()-1);
            printErrorLocation();
            exit(E_GRAMMAR);
        }

        // NOTE: PATTERN (mode): execute and instruct mode just operate opd/opr stack in different way, but
        // *must* with same push/pop pace.

        if (m_mode_execute) {
            Opd opdv = m_opd_stack.pop();
            std::string assign_idf = _2idf(m_opd_stack.pop());
            double assign_v = _isidf(opdv)? getIdfValue(opdv.str): opdv.num;
            assignValueToIdf(assign_idf, assign_v, false);
            // clean current ctxt from ctxt stack after consumed
        }

        if (m_mode_instruct) {
            m_opd_stack.pop();
            std::string assign_idf = _2idf(m_opd_stack.pop());
            instruct("store", assign_idf.c_str());
        }

        m_expect_char_types = {};
        popCtxtStackTill(STMT_DECLARE_ASSIGN);

    } else if (ctxt == STMT_SCOPE_DECLARE_ASSIGN) {
        if (m_opd_stack.count() < 3) { // base + 2
            error("two opds need to form a assign statement, while %d gotten", m_opd_stack.count());
            printErrorLocation();
            exit(E_GRAMMAR);
        } else {
            m_expect_char_types = {};
        }

        Opd opdv = m_opd_stack.pop();
        double assign_v = _isidf(opdv)? getIdfValue(opdv.str): opdv.num;
        std::string assign_idf = _2idf(m_opd_stack.pop());
        assignValueToIdf(assign_idf, assign_v, true);
        // TODO: clean current ctxt from ctxt stack after consumed

        instruct("store_local", assign_idf.c_str());

    } else if (ctxt == LOOP_BREAK) { // 'break;' or 'break ;'
        int key = m_lcb_count;
        while(key >= 0 && (m_stmt_while_cond.find(key) == m_stmt_while_cond.end())) --key;
        std::vector<WhileCond>& while_conds = m_stmt_while_cond[key];
        if (while_conds.size() == 0) {
            print("no while cond found, should not happen, key: %d", key);
            printErrorLocation();
            syntax(ctxt);
            exit(E_GRAMMAR);
        }

        // ??? no need to check ???
        WhileCond tailing_cond = while_conds[while_conds.size()-1];
        bool gen_instruct_once = false; // to ensure generate instruct only once
        if (m_mode_execute) {
            if (tailing_cond.value == 0) { gen_instruct_once = true; }
        } else {
            gen_instruct_once = true;
        }
        if (gen_instruct_once) {
            instruct("jmp", tailing_cond.jz_label.c_str());
        }

        print("TODO: to ignore while-block, just skip to balanced '}', no syntax check for skipped content");
        if (!skipToBalancedRCB(m_stmt_loop_break_wrapped_depth)) {
            error("while: no balanced } found");
            printErrorLocation();
            syntax(ctxt);
            exit(E_GRAMMAR);
        }

        print("m_parse_pos:%d, rest input: \"%s\"", m_parse_pos, &m_arithmetic_expression[m_parse_pos]);
        if (m_mode_execute) {
            assert(nextChar(true) == '}'); // should be loop block closing curly brace
        }

        popCtxtStackTill(STMT_WHILE_BLOCK, false);

        // current:
        // after skipToBalancedRCB:
        // m_parse_pos: 1 char before while block's right curly brace
        // state: ST_IDF: 'break;'
        // ctxt: STMT_WHILE_BLOCK
        // next char: input[m_parse_pos+1] == '}'
        // so handleRCB will process on 'STMT_WHILE_BLOCK'

        assert(m_ctxt_stack.top() == STMT_WHILE_BLOCK);
        print("keep STMT_WHILE_BLOCK at ctxt top, handleRCB will process it properly, mainly for cleaning");

        m_state_next_certained = ST_BGN;
        m_expect_char_types = {};
        m_stmt_loop_break_ed = true;
        return true;

    } else if (ctxt == LOOP_CONTINUE) { // 'continue;' or 'continue ;'
        int key = m_lcb_count;
        while(key >= 0 && (m_stmt_while_cond.find(key) == m_stmt_while_cond.end())) --key;
        std::vector<WhileCond>& while_conds = m_stmt_while_cond[key];
        if (while_conds.size() == 0) {
            print("no while cond found, should not happen, key: %d", key);
            printErrorLocation();
            syntax(ctxt);
            exit(E_GRAMMAR);
        }

        WhileCond tailing_cond = while_conds[while_conds.size()-1];

        print("continue-ed");

        if (m_mode_execute) {
            popCtxtStackTill(STMT_WHILE, true);

            // NOTE: we do not clear tailing_cond for `continue`, so handleALP can treat this
            // loop block as same block. useful for generating instruction.

            m_parse_pos = tailing_cond.start_pos;
            dia("handleSMC: (`continue;`) jump back to while head");

            m_lcb_count -= (1+m_stmt_loop_continue_wrapped_depth); // while lps + lps of wrapped blocks
            m_state_next_certained = ST_BGN;
            m_expect_char_types = {};

            g__log__parse_pos_changed = true;

            // just jump back is enough, the tailing clean work is done by next loop turn,
            // even condition of next loop turn is false.

            return true;
        }

        if (m_mode_instruct) {
            if (m_gen_instruct_once_map.find(m_parse_pos) == m_gen_instruct_once_map.end()) {
                m_gen_instruct_once_map[m_parse_pos] = 1;
                instruct("jmp", tailing_cond.start_label.c_str());

                m_ctxt_stack.pop();
                m_state_next_certained = ST_BGN;
                m_expect_char_types = {};
            }

            return true;
        }

    } else if (ctxt == FUNCTION_RETURN) { // 'return;' or 'return ;'
        // PATTERN (mode)
        if (m_mode_execute) {
            m_parse_pos = m_arithmetic_expression.size();
        }
        if (m_mode_instruct) {
            instruct("return", "");
        }
        m_expect_char_types = {};
        m_return_value_ptr = NULL;
        popCtxtStackTill(FUNCTION_RETURN);
        return true;

    } else if (ctxt == FUNCTION_RETURN_VALUE) { // 'return xxx;'
        // PATTERN (mode)
        if (m_mode_execute) {
            m_parse_pos = m_arithmetic_expression.size();
        }
        if (m_mode_instruct) {
            instruct("return", "");
        }
        m_expect_char_types = {};
        // WE have no clue function need return a value or not, so
        // no error here, checking should be done at caller side
        if (m_opd_stack.count() >= 2) {
            m_return_value_ptr = &(m_opd_stack.top());
            // FIXME: assert failed for recursively call (eg. fib.al)
            // assert(m_return_value_ptr->stmt_count == m_stmt_count-1);
        }
        popCtxtStackTill(FUNCTION_RETURN);
        return true;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
    }

    // clean CTXT_BGN, CTXT_EXP.
    ContextType _ctxt = m_ctxt_stack.top();
    while(_ctxt != CTXT_STACK_BOTTOM_BASE && (_ctxt == CTXT_BGN || _ctxt == CTXT_EXP)) {
        print("m_ctxt_stack.pop %s", getContextTypeStr(_ctxt));
        m_ctxt_stack.pop();
        _ctxt = m_ctxt_stack.top();
    }

    ////////////////////////////////////////////////////////////////

    // reset everything
    m_id = "";
    m_id_spc_occurred = false;
    m_lp_count = 0;
    m_expect_char_types = {};

    pushContextBGN();

    m_stmt_assign_key = "";

    while (!m_opd_stack.empty() && m_opd_stack.top().stmt_count == m_stmt_count) {
        m_opd_stack.pop();
    }

    print("m_opd_stack.count() = %d", m_opd_stack.count());
    dia("-:handleSMC:1");

    dia("handleSMC:+");

    return true;
}

void ArithmeticExpression::pushContextBGN() {
    print("pushing CTXT_BGN if top not CTXT_BGN ...");
    bool top_already_ctxt_bgn = !m_ctxt_stack.empty() && m_ctxt_stack.top() == CTXT_BGN;
    if (!top_already_ctxt_bgn) {
        m_ctxt_stack.push(CTXT_BGN);
    }
}

bool ArithmeticExpression::handleSEQ() {
    dia("-:handleSEQ");

    ++m_token_idx;

    // :=
    if (m_state == ST_CLN) {
        m_ctxt_stack.push(STMT_SCOPE_DECLARE_ASSIGN);
        m_stmt_assign_key = m_id;
        m_id = "";
        if (m_id_spc_occurred) m_id_spc_occurred = false;
        m_state_next_certained = ST_BGN;
        return true;
    }

    // others
    // = or ==
    bool hasAtLeastTwoSymbolEqual = (m_parse_pos+1) < m_arithmetic_expression.size() && m_arithmetic_expression[m_parse_pos+1] == '=';

    if (hasAtLeastTwoSymbolEqual) {
        // treat it as '==' operator
        ++m_parse_pos;
        m_state_next_certained = ST_OPR;
        return handleOPR('e');
    } else {
        ContextType ctxt = m_ctxt_stack.top();

        if (ctxt == CTXT_BGN || ctxt == STMT_IF_BLOCK || ctxt == STMT_ELIF_BLOCK || ctxt == STMT_ELSE_BLOCK || ctxt == STMT_WHILE_BLOCK || ctxt == PURE_BLOCK) {
            if (m_state == ST_IDF && (m_state_prev == ST_BGN || m_state_prev == ST_IDF)) { // more restrict grammer
                // treat it as assign statement
                m_ctxt_stack.push(STMT_DECLARE_ASSIGN);

                // TODO: [2026-10-27] remove m_stmt_assign_key.
                m_stmt_assign_key = m_id;
                m_id = "";

                if (m_id_spc_occurred) m_id_spc_occurred = false;
                m_state_next_certained = ST_BGN;
                m_expect_char_types = {CT_ALP, CT_FLG, CT_LP, CT_NUM, CT_SPC};
                return true;
            }
        } else {
            dia("handleSEQ");
            error("single '=' can only be used as assign statement: 'id = ...;', should not be part of contextType:%s", getContextTypeStr(ctxt));
            printErrorLocation();
            exit(E_GRAMMAR);
        }

        dia("handleSEQ");
        error("single '=' can only be used as assign statement: 'id = ...;'");
        printErrorLocation();
        exit(E_GRAMMAR);
    }

    return true;
}

bool ArithmeticExpression::handleAMP() {
    dia("-:handleAMP");

    ++m_token_idx;

    // &&
    bool hasAtLeastTwoAMP = (m_parse_pos+1) < m_arithmetic_expression.size() && m_arithmetic_expression[m_parse_pos+1] == '&';

    if (hasAtLeastTwoAMP) {
        // treat it as '&&' operator
        ++m_parse_pos;
        m_state_next_certained = ST_OPR;
        return handleOPR('a'); // and
    } else {
        error("single '&' not supported yet");
        dia("handleAMP:+");
        return false;
    }
    dia("handleAMP:+");
    return true;
}

bool ArithmeticExpression::handleVBR() {
    dia("-:handleVBR");

    ++m_token_idx;

    // ||
    bool hasAtLeastTwoVBR = (m_parse_pos+1) < m_arithmetic_expression.size() && m_arithmetic_expression[m_parse_pos+1] == '|';

    if (hasAtLeastTwoVBR) {
        // treat it as '||' operator
        ++m_parse_pos;
        m_state_next_certained = ST_OPR;
        return handleOPR('o'); // or
    } else {
        error("single '|' not supported yet");
        dia("handleVBR:+");
        return false;
    }
    dia("handleVBR:+");
    return true;
}

bool ArithmeticExpression::handleEXM() {
    ++m_token_idx;

    // TODO: handleEXM is useless, use handleOPR directly
    return handleOPR('!');
}

void ArithmeticExpression::checkFollowingIforElif() {
    if (m_stmt_if_cond.find(m_lcb_count) == m_stmt_if_cond.end()) {
        m_stmt_if_cond[m_lcb_count] = {};
    }
    std::vector<IfCond>& if_elif_conds = m_stmt_if_cond[m_lcb_count];
    if (if_elif_conds.size() == 0) {
        error("`elif` statement must follow `if` statement");
        printErrorLocation();
        exit(E_GRAMMAR);
    }
}

bool ArithmeticExpression::handleLCB() {
    dia("-:handleLCB");

    ++m_token_idx;
    ++m_stmt_count;

    if (m_lp_count > 0) {
        error("'{' not allowed inside ()");
        printErrorLocation();
        exit(E_SYNTAX);
    }

    if (m_id_spc_occurred) {
        m_id_spc_occurred = false;
    }

    ContextType ctxt = m_ctxt_stack.top();
    print("ctxt=%s", getContextTypeStr(ctxt));

    if (ctxt == CTXT_EXP) {     // only allow `XXX_CONDITION {`
        int step = 0;
        ContextType _t = m_ctxt_stack.top();
        while (_t != CTXT_STACK_BOTTOM_BASE && (_t == CTXT_EXP)) {
            _t = m_ctxt_stack.top(--step);
        }

        if (_t == CTXT_STACK_BOTTOM_BASE) {
            error("ctxt stack contains no XXX_CONDITION");
            printErrorLocation();
            exit(E_SYNTAX);
        }

        if (_t != STMT_IF_COND && _t != STMT_ELIF_COND && _t != STMT_WHILE_COND) {
            error("no XXX_CONDITION found, invalid `non-XXX_CONDITION {`");
            printErrorLocation();
            exit(E_SYNTAX);
        }

    } else if (ctxt == STMT_ELSE) {
        // NOTE: no exp before this context pos needed to evaluate, so process immediately

        const int if_cond_key = m_lcb_count;
        if (m_stmt_if_cond.find(if_cond_key) == m_stmt_if_cond.end()) {
            error("else: no if/elif found before this else");
            printErrorLocation();
            syntax(ctxt);
            exit(E_GRAMMAR);
        }

        std::vector<IfCond>& if_elif_conds = m_stmt_if_cond[if_cond_key];
        if (if_elif_conds.empty()) {
            error("else: if/elif found, but cond value list is empty, should not happen");
            printErrorLocation();
            syntax(ctxt);
            exit(E_SHOULD_NOT_HAPPEN);
        }

        // calculate
        bool pre_cond_all_zero = true;
        for (int i = 0; i < if_elif_conds.size(); i++) {
            if (if_elif_conds[i].value != 0) {
                pre_cond_all_zero = false;
                break;
            }
        }
        std::string jz_label = std::string("IF_")+std::to_string(m_parse_pos);
        if_elif_conds.push_back({m_parse_pos, jz_label, IF_COND_TYPE_ELSE, pre_cond_all_zero?1:0});

        if (pre_cond_all_zero == true) {
            m_ctxt_stack.push(STMT_ELSE_BLOCK);
            m_expect_char_types = {};

        } else {
            m_ctxt_stack.push(STMT_ELSE_BLOCK);
            m_expect_char_types = {};

            print("TODO: to ignore else-block, just skip to balanced '}'");
            if (!skipToBalancedRCB()) {
                error("else: no balanced } found to close else block");
                printErrorLocation();
                syntax(ctxt);
                exit(E_SYNTAX);
            }
        }

        m_state_next_certained = ST_BGN;
        ++m_lcb_count; g_lcb_count = m_lcb_count;
        return true;

    } else if (ctxt == FUNCTION_CALL) {
        // NOTE: no exp before this context pos needed to evaluate, so process immediately
        dia("handleLCB: FUNCTION_CALL");
        print("now, we are in block of called function, merge m_idf_pre_defined_scoped_map into m_idf_map");

        // NOTE: m_idf_pre_defined_scoped_map will be treated as local variables, mainly for
        // passing function arguments which need treated as local vars
        //
        // `function f(a,b) {}`
        //     with first arguemt value as 1, second argument value as 2
        // `f(1,2) { /* code */ }`
        //     are intepreted as:
        // `f() {
        //     a:=1; b:=2;
        //     /* code */
        // }`
        //
        // for now, we do not refer function argument, so barely,
        // it's just a marker of arguments index.

        // count beginning '{', and now, with m_dpeth and m_lcb_count properly set, we are in right
        // scope so assignValueToIdf works as expected.
        ++m_lcb_count; g_lcb_count = m_lcb_count;

        for (const auto& item : m_idf_pre_defined_scoped_map) {
            assignValueToIdf(item.first, item.second, true); // :=
        }
        dia("handleLCB: after idf pre defined scoped map merge");

        pushContextBGN();
        m_state_next_certained = ST_BGN;

        return true;

    } else if (ctxt == FUNCTION_ARGS) {
        // NOTE: no exp before this context pos needed to evaluate, so process immediately

        m_ctxt_stack.push(FUNCTION_BLOCK);
        m_expect_char_types = {};

        // TODO register function definition meta
        // record from definition's '{', so we can run from here
        int exec_begin = m_parse_pos;
        m_function_declare_map[m_function_declare_cur_name].exec_begin = exec_begin;
        m_function_declare_map[m_function_declare_cur_name].args = m_function_declare_cur_argidfs;
        m_function_declare_exec_begin_name_map[exec_begin] = m_function_declare_cur_name;

        if (!skipToBalancedRCB()) {
            error("function: no balanced ending-block symbol '}' found");
            printErrorLocation();
            syntax(ctxt);
            exit(E_GRAMMAR);
        }

        // ' } '   =>   ' } '
        //  ^              ^
        //  m_parse_pos    exec_end
        m_function_declare_map[m_function_declare_cur_name].exec_end = m_parse_pos + 2;

        // reset temp vars after consumed
        m_function_declare_cur_name = "";
        m_function_declare_cur_argidfs = {};

        pushContextBGN();
        m_state_next_certained = ST_BGN;
        ++m_lcb_count; g_lcb_count = m_lcb_count;
        return true;

    } else {
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
    }

    print("process '{' self");

    ////////////////////////////////////////////////////////////////
    // do not rely on context-free m_id, it can not be used to construct grammar

    // // NOTE: process case "if|elif idf {}" specifically
    // // get opd stack well-prepared before calculate with opr stack.
    // if (m_id == "if" || m_id == "elif") {
    //     if (m_opd_stack.empty()) {
    //         error("no condition found for \"%s\"", m_id.c_str());
    //         printErrorLocation();
    //         exit(E_GRAMMAR);
    //     }
    // }

    // if (m_opd_stack.empty() && !m_id.empty() && ( m_id != "else" )) {
    //     pushOpdIdfValue(m_id);
    //     m_id = ""; // reset after consumed
    // }

    ////////////////////////////////////////////////////////////////

    print("calculate all oprs");
    int top;
    while (!m_opr_stack.empty() && (top = m_opr_stack.top().v) != LOWEST_PRIO_OP) {
        if (!calculate(top)) return false;
        m_opr_stack.pop();
    }

    dia("-:handleLCB:after-calculate");


    // NOTE: clear m_stmt_if_cond
    // for those key larger than m_lcb_count, clear the value
    // TODO: maybe just clean vector value is good enough, for later reuse.

    print("lcb count:%d", m_lcb_count);

    for (auto it = m_stmt_if_cond.begin(); it != m_stmt_if_cond.end();) {
        if (it->first > m_lcb_count) {
            print("NOTE: erase m_stmt_if_cond[%d], coz m_lcb_count=%d", it->first, m_lcb_count);
            it = m_stmt_if_cond.erase(it);
        } else {
            ++it;
        }
    }

    // post-process

    ctxt = m_ctxt_stack.top();

    if (ctxt == CTXT_BGN || ctxt == STMT_IF_BLOCK || ctxt == STMT_ELIF_BLOCK || ctxt == STMT_ELSE_BLOCK || ctxt == STMT_WHILE_BLOCK || ctxt == PURE_BLOCK) {
        ++m_lcb_count; g_lcb_count = m_lcb_count;

        // must record it, for counting lcb count when loop `break` track back the ctxt stack
        m_ctxt_stack.push(PURE_BLOCK);
        m_expect_char_types = {};
        m_state_next_certained = ST_BGN;
        return true;

    } else if (ctxt == STMT_IF_COND) {
        // condition
        // why always process top opd, coz opr stack can be empty, so idf opd will
        // never be calculated. esp. for case:
        // `x=1; if x {}`

        // TODO: like "while" put in "if" every first

        Opd top = m_opd_stack.top();
        if (_isbase(top)) {
            error("no condition found for context: %s", getContextTypeStr(ctxt));
            printErrorLocation();
            exit(E_GRAMMAR);
        } else if (_isidf(top)) {
            std::string idf = _2str(m_opd_stack.pop());
            pushOpdIdfValue(idf);
        } else if (_isnum(top)) {
            // ok, do nothing
        } else if (_isstr(top)) {
            print("TODO");
            exit(0);
        }

        if (m_stmt_if_cond.find(m_lcb_count) == m_stmt_if_cond.end()) {
            m_stmt_if_cond[m_lcb_count] = {};
        }
        std::vector<IfCond>& if_elif_conds = m_stmt_if_cond[m_lcb_count];

        int cond = _2num(m_opd_stack.pop()) != 0? 1: 0;
        std::string jz_label = std::string("IF_")+std::to_string(m_parse_pos);

        if_elif_conds.push_back({m_parse_pos, jz_label, IF_COND_TYPE_IF, cond});

        if (cond != 0) {
            m_ctxt_stack.push(STMT_IF_BLOCK);
            m_expect_char_types = {}; // clear

        } else {
            m_ctxt_stack.push(STMT_IF_BLOCK);
            m_expect_char_types = {}; // clear

            print("TODO: to ignore if-block, just skip to balanced '}', no syntax check for skipped content");
            if (!skipToBalancedRCB()) {
                error("if: no balanced } found");
                printErrorLocation();
                syntax(ctxt);
                exit(E_GRAMMAR);
            }
        }

        m_state_next_certained = ST_BGN;
        ++m_lcb_count; g_lcb_count = m_lcb_count;

        instruct("jz", jz_label.c_str());

        return true;

    } else if (ctxt == STMT_ELIF_COND) {
        // condition
        // why always process top opd, coz opr stack can be empty, so idf opd will
        // never be calculated. esp. for case:
        // `x=1; if x {}`

        Opd top = m_opd_stack.top();
        if (_isbase(top)) {
            error("no condition found for context: %s", getContextTypeStr(ctxt));
            printErrorLocation();
            exit(E_GRAMMAR);
        } else if (_isidf(top)) {
            std::string idf = _2str(m_opd_stack.pop());
            pushOpdIdfValue(idf);
        } else if (_isnum(top)) {
            // ok, do nothing
        } else if (_isstr(top)) {
            print("TODO");
            exit(0);
        }

        if (m_stmt_if_cond.find(m_lcb_count) == m_stmt_if_cond.end()) {
            m_stmt_if_cond[m_lcb_count] = {};
        }
        std::vector<IfCond>& if_elif_conds = m_stmt_if_cond[m_lcb_count];

        if (if_elif_conds.size() == 0) {
            error("`elif` statement must follow `if` statement");
            printErrorLocation();
            exit(E_GRAMMAR);
        }

        // pre if/elif conditions
        bool pre_cond_all_zero = true;
        for (int i = 0; i < if_elif_conds.size(); i++) {
            if (if_elif_conds[i].value != 0) {
                pre_cond_all_zero = false;
                break;
            }
        }

        // self condition
        int elif_cond = _2num(m_opd_stack.pop()) !=0? 1: 0;
        std::string jz_label = std::string("IF_")+std::to_string(m_parse_pos);
        if_elif_conds.push_back({m_parse_pos, jz_label, IF_COND_TYPE_ELIF, elif_cond});

        int cond = (pre_cond_all_zero == true && elif_cond != 0)? 1: 0;

        if (cond != 0) {
            m_ctxt_stack.push(STMT_ELIF_BLOCK);
            m_expect_char_types = {}; // clear

        } else {
            m_ctxt_stack.push(STMT_ELIF_BLOCK);
            m_expect_char_types = {}; // clear

            print("TODO: to ignore elif-block, just skip to balanced '}', no syntax check for skipped content");
            if (!skipToBalancedRCB()) {
                error("elif: no balanced } found");
                printErrorLocation();
                exit(E_SYNTAX);
            }
        }

        m_state_next_certained = ST_BGN;
        ++m_lcb_count; g_lcb_count = m_lcb_count;

        instruct("jz", jz_label.c_str());

        return true;

    } else if (ctxt == STMT_WHILE_COND) {
        // condition
        // why always process top opd, coz opr stack can be empty, so idf opd will
        // never be calculated. esp. for case:
        // `x=1; while x {}`

        Opd top = m_opd_stack.top();
        if (_isbase(top)) {
            error("no condition found for context: %s", getContextTypeStr(ctxt));
            printErrorLocation();
            exit(E_GRAMMAR);
        } else if (_isidf(top)) {
            std::string idf = _2str(m_opd_stack.pop());
            pushOpdIdfValue(idf);
        } else if (_isnum(top)) {
            // ok, do nothing
        } else if (_isstr(top)) {
            print("TODO");
            exit(0);
        }

        // save condition value
        if (m_stmt_while_cond.find(m_lcb_count) == m_stmt_while_cond.end()) {
            m_stmt_while_cond[m_lcb_count] = {};
        }
        std::vector<WhileCond>& while_conds = m_stmt_while_cond[m_lcb_count];

        print("m_opd_stack.top(): %g", _2num(m_opd_stack.top()));

        int cond = _2num(m_opd_stack.pop()) != 0? 1: 0;
        if (while_conds.size() == 0) {
            error("no while cond found, should not happend");
            printErrorLocation();
            exit(E_DEV_ERROR);
        }

        WhileCond& tailing_cond = while_conds[while_conds.size()-1]; // must be referred to asign value

        // we will go back to while head for next while turn, so it the tailing cond is old
        // one, do nothing, else, record it
        print("set while condition value: %d", cond);
        tailing_cond.value = cond;

        if (cond != 0) {
            m_ctxt_stack.push(STMT_WHILE_BLOCK);
            m_expect_char_types = {}; // clear

        } else {
            m_ctxt_stack.push(STMT_WHILE_BLOCK); // so more tailing-work will be done at handleRCB
            m_expect_char_types = {}; // clear

            print("TODO: to ignore while-block, just skip to balanced '}', no syntax check for skipped content");
            if (!skipToBalancedRCB()) {
                error("while: no balanced } found");
                printErrorLocation();
                syntax(ctxt);
                exit(E_GRAMMAR);
            }
        }

        m_state_next_certained = ST_BGN;
        ++m_lcb_count; g_lcb_count = m_lcb_count;

        instruct("jz", tailing_cond.jz_label.c_str());

        return true;

    } else {                    // other context
        warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));

        m_state_next_certained = ST_BGN;
        ++m_lcb_count; g_lcb_count = m_lcb_count;
        return true;
    }

    error("should not come here");
    printErrorLocation();
    exit(E_DEV_ERROR);
    return false;
}

// return bool to give back control to caller, eg. print more precise error log
bool ArithmeticExpression::skipToBalancedRCB(int extra_lcb_count_to_skip) {
    int size = m_arithmetic_expression.size();
    print("-: m_parse_pos: %d, input size: %d, char: '%c', m_lcb_count: %d, extra_lcb_count_to_skip: %d", m_parse_pos, size, m_arithmetic_expression[m_parse_pos], m_lcb_count, extra_lcb_count_to_skip);

    // if gen instruct, all code need to be parsed, but not actually execute it.
    if (m_mode_instruct) { // need to generate instruction, but do not execute
        return true;
    }

    int n_skiped_lcb = 0;
    bool found = false;

    // TODO: to process '}' inside string
    int parse_pos_start_skip = m_parse_pos;

    while (++m_parse_pos < size) {
        const char& c = m_arithmetic_expression.at(m_parse_pos);
        print("skip char: '%c' @ %d", c, m_parse_pos);

        if (c == '\n') {
            ++m_ln_count;
            // for log
            g_ln_count = m_ln_count;
            int next_char_pos = m_parse_pos+1;
            if (next_char_pos < size) {
                g__log__cur_pos = &m_arithmetic_expression[next_char_pos];
                g__log__line_begin = &m_arithmetic_expression[next_char_pos];
                g__log__line_end = strchr(&m_arithmetic_expression[next_char_pos], '\n');
            }
        }

        switch(c) {
        case '{': ++n_skiped_lcb; break;
        case '}': --n_skiped_lcb; break;
        default: break;
        }
        if (n_skiped_lcb == -(1 + extra_lcb_count_to_skip)) { // balanced } for starting '{' found
            print("!: balanced } found, m_parse_pos: %d, m_lcb_count: %d", m_parse_pos, m_lcb_count);
            dia("skipToBalancedRCB: balanced-}-found");
            found = true;
            break;
        }
    }

    if (!found) {
        error("skipToBalancedRCB: balanced '}' not found");
        dia("skipToBalancedRCB:");
        printErrorLocation();
        return false;
    }

    if (extra_lcb_count_to_skip) { m_lcb_count -= extra_lcb_count_to_skip; }
    --m_parse_pos;
    // after `--m_parse_pos`, we are here ' }',  so parse get chance to process '{'
    //                                     ^
    //                                     m_parse_pos
    if (g__log__level) {
        std::string skiped_content = m_arithmetic_expression.substr(parse_pos_start_skip, m_parse_pos-parse_pos_start_skip);
        print("skiped content: \"%s\"", skiped_content.c_str());
    }

    g__log__parse_pos_changed = true;
    return true;
}

void ArithmeticExpression::popCtxtStackTill(ContextType t, bool popTargetCtxtAlong) {
    // pop ctxt stack till @t, and pop @t too if popTargetCtxtAlong is true
    print("popCtxtStackTill t = %s, popTargetCtxtAlong: %d", getContextTypeStr(t), popTargetCtxtAlong);

    ContextType top = m_ctxt_stack.top();
    while (top != CTXT_STACK_BOTTOM_BASE && top != t) {
        print("pop-ing %s", getContextTypeStr(top));
        m_ctxt_stack.pop();
        top = m_ctxt_stack.top();
    }
    if (top == CTXT_STACK_BOTTOM_BASE) {
        error("%s not found from m_ctxt_stack. should not happen", getContextTypeStr(t));
        printErrorLocation();
        syntax(t);
        exit(E_GRAMMAR);
    }
    assert(top == t);
    if (popTargetCtxtAlong) {
        print("pop %s - popTargetCtxtAlong", getContextTypeStr(top));
        m_ctxt_stack.pop();
    }
}

bool ArithmeticExpression::handleRCB() {
    dia("-:handleRCB");

    ++m_token_idx;
    ++m_stmt_count;

    if (m_lp_count > 0) {
        error("'}' not allowed inside ()");
        handleERR();
        exit(E_SYNTAX);
    }

    // firstly, ensure balanced left curly brace exists
    if (m_lcb_count == 0) {
        error("no balanced left curly brace found");
        printErrorLocation();
        exit(E_GRAMMAR);
    }

    ////////////////////////////////////////////////////////////////
    // support syntax: "idf}", due to last statement of block can ignore statement
    // terminal marker: ';'
    // TODO: maybe normalize syntax: *ALWAYS && MUST* use ';' as statement terminal
    //
    // x=2; y=0; if 1{y=x} print(y)
    //              ^^

    // FIXME: [2026-11-27] this should not be coded, ';' should handle everything properly,
    // this mainly caused by our non-forced-smc-as-statement-terminal-char, we should force
    // using ';' as statement ternimal symbol to fix this.
    if (0) {
        // why?
        print("prepare opds for last ';'-missing statement in block");
        Opd top_opd = m_opd_stack.top();
        if (_isidf(top_opd) && top_opd.token_idx == m_token_idx-1) {
            m_opd_stack.pop();
            pushOpdIdfValue(_2idf(top_opd));
        }

        // why?
        print("calculate for last ';'-missing statement in block");
        int top_opr;
        while (!m_opr_stack.empty() && (top_opr = m_opr_stack.top().v) != LOWEST_PRIO_OP) {
            if (!calculate(top_opr)) return false;
            m_opr_stack.pop();
        }
    }

    // NOTE: block exists in following cases:
    //
    // - `{}`                  : pure empty block
    // - `if/elif/else {}`     : if control flow block
    // - `while {}`            : while block
    // - `function fn(...) {}` : function block
    // ...
    // check one by one

    ContextType ctxt = m_ctxt_stack.top();
    print("ctxt: %s", getContextTypeStr(ctxt));

    // process LOOP_BREAK, coz it's keyword, only ensure it's in a loop(eg. while),
    // but not necessary be *right* in loop block, it can wrapped in if/elif/else
    // block, or pure block, whatever, just ensure it's wrapped in loop block.

    if (ctxt == LOOP_BREAK) {   // 'break }'
        int key = m_lcb_count;
        while(key >= 0 && (m_stmt_while_cond.find(key) == m_stmt_while_cond.end())) --key;
        std::vector<WhileCond>& while_conds = m_stmt_while_cond[key];
        if (while_conds.size() == 0) {
            print("no while cond found, should not happen, key: %d", key);
            printErrorLocation();
            syntax(ctxt);
            exit(E_GRAMMAR);
        }

        if (m_mode_instruct) {
            WhileCond tailing_cond = while_conds[while_conds.size()-1];
            instruct("jmp", tailing_cond.jz_label.c_str());
        }

        // set member properties properly
        // clean context stack: pop to STMT_WHILE_BLOCK
        if (m_mode_execute) {
            popCtxtStackTill(STMT_WHILE_BLOCK, false);
            print("keep STMT_WHILE_BLOCK at ctxt top, handleEnd will process it properly");
            assert(m_ctxt_stack.top() == STMT_WHILE_BLOCK);

            m_state_next_certained = ST_BGN;
            m_expect_char_types = {};
            m_stmt_loop_break_ed = true;
        }

        // NOTE: so, do not gen instruct while executing, other wise stack will mess up
        if (m_mode_instruct) {
            m_ctxt_stack.pop(); // pop LOOP_BREAK

            m_state_next_certained = ST_BGN;
            m_expect_char_types = {};
            m_stmt_loop_break_ed = true;
        }

        // set mext char properly
        if (m_stmt_loop_break_wrapped_depth == 0) { // `while {... break}`
            // now, 'break' in *right* in while block and followed exactly by block ending curly brack
            // *and* are now already at that '}', so no need to skip to loop block ending rcb

            // current:
            // m_parse_pos: '}' (loop block rcb)
            // state: ST_IDF
            // ctxt: STMT_WHILE_BLOCK
            // so we will not return here, will re-use '}' to process ctxt STMT_WHILE_BLOCK

            if (m_mode_execute) {
                dia("handleRCB: go on to process STMT_WHILE_BLOCK");
            }

        } else {
            // here, 'break' been wrapped, so, need to skip to the while block closing '}', why we use
            // `m_stmt_loop_break_wrapped_depth-1`, because skipToBalancedRCB
            // process from next char (++m_parse_pos), which will miss-counting current '}', and
            // skipToBalancedRCB's found logic rely on count of '}', so we
            // take account of current '}' before call skipToBalancedRCB.
            // and also, update the m_lcb_count cause '}' been met here.
            // and with this charactar of skipToBalancedRCB, call handleRCB
            // in any place of handleRCB, should use this same process.

            if (m_mode_execute) {
                --m_lcb_count; g_lcb_count = m_lcb_count;
            }

            if (!skipToBalancedRCB(m_stmt_loop_break_wrapped_depth-1)) {
                error("while: no balanced } found");
                printErrorLocation();
                syntax(ctxt);
                exit(E_GRAMMAR);
            }
            print("m_parse_pos:%d, rest input: \"%s\"", m_parse_pos, &m_arithmetic_expression[m_parse_pos]);

            if (m_mode_execute) {
                assert(nextChar(true) == '}'); // should be loop block closing curly brace
            }

            if (m_mode_execute) {
                // current:
                // m_parse_pos: 1 left char before '}' (loop block rcb)
                // state: ST_IDF: inherit from idf/keyword 'break'
                // ctxt: STMT_WHILE_BLOCK
                // next char: input[m_parse_pos+1] == '}'
                // so we will return here to use next *parse+handle* turn which will call
                // handleRCB to process ctxt 'STMT_WHILE_BLOCK'

                dia("handleRCB: return to use next *parse+handle* turn to process STMT_WHILE_BLOCK");
                return true;
            }
        }
    } else if (ctxt == LOOP_CONTINUE ) {   // for both right/wrapped 'continue }'
        // TODO: can be optimized as `key = m_lcb_count - m_stmt_loop_continue_wrapped_depth - 1`
        int key = m_lcb_count;
        while(key >= 0 && (m_stmt_while_cond.find(key) == m_stmt_while_cond.end())) --key;
        std::vector<WhileCond>& while_conds = m_stmt_while_cond[key];
        if (while_conds.size() == 0) {
            print("no while cond found, should not happen, key: %d", key);
            printErrorLocation();
            syntax(ctxt);
            exit(E_GRAMMAR);
        }
        WhileCond tailing_cond = while_conds[while_conds.size()-1];
        print("continue-ed");

        if (m_mode_execute) {
            popCtxtStackTill(STMT_WHILE, true);

            // NOTE: we do not clear tailing_cond for `continue`, so handleALP can treat this
            // loop block as same block. useful for generating instruction.

            m_parse_pos = tailing_cond.start_pos;
            dia("handleRCB: (`continue}`) jump back to while head");

            m_lcb_count -= (1+m_stmt_loop_continue_wrapped_depth); // while lps + lps of wrapped blocks
            m_state_next_certained = ST_BGN;
            m_expect_char_types = {};

            g__log__parse_pos_changed = true;

            // just jump back is enough, the tailing clean work is done by next loop turn,
            // even condition of next loop turn is false.
            return true;
        }

        if (m_mode_instruct) {
            if (m_gen_instruct_once_map.find(m_parse_pos) == m_gen_instruct_once_map.end()) {
                m_gen_instruct_once_map[m_parse_pos] = 1;
                instruct("jmp", tailing_cond.start_label.c_str());

            }

            // delegate to following STMT_WHILE_BLOCK, do not return here
            m_state_next_certained = ST_BGN;
            m_expect_char_types = {};
            m_ctxt_stack.pop();
        }
    }

    // NOTE: find context type to which current block's openning '{' belongs
    int step = 0;
    ContextType block_ctxt = m_ctxt_stack.top(step);
    while (-1*step < m_ctxt_stack.count()-1 && (
               block_ctxt != STMT_IF_BLOCK &&
               block_ctxt != STMT_ELIF_BLOCK &&
               block_ctxt != STMT_ELSE_BLOCK &&
               block_ctxt != STMT_WHILE_BLOCK &&
               block_ctxt != PURE_BLOCK &&
               block_ctxt != FUNCTION_BLOCK &&
               block_ctxt != FUNCTION_CALL
               )) {
        --step;
        block_ctxt = m_ctxt_stack.top(step);
    }
    if (-1*step == m_ctxt_stack.count()-1) {
        error("no lcb context type found for current balanced '{' belongs");
        printErrorLocation();
        exit(E_GRAMMAR);
    }
    print("block_ctxt: %s", getContextTypeStr(block_ctxt));

    int loop_start_pos = -2;

    if (block_ctxt == STMT_IF_BLOCK || block_ctxt == STMT_ELIF_BLOCK || block_ctxt == STMT_ELSE_BLOCK) {

        int if_cond_key = m_lcb_count - 1;
        std::vector<IfCond>& if_elif_else_conds = m_stmt_if_cond[if_cond_key];
        assert(if_elif_else_conds.size()>0);

        int if_elif_else_chain_ukey = if_elif_else_conds[0].ukey;
        IfCond tailing_cond = if_elif_else_conds[if_elif_else_conds.size()-1];

        bool tailing_cond_followed_with_elif = false;
        bool tailing_cond_followed_with_else = false;

        if (tailing_cond.type == IF_COND_TYPE_IF || tailing_cond.type == IF_COND_TYPE_ELIF) {
            std::string token = nextToken();
            print("next token:\"%s\"", token.c_str());

            if (token == "elif") {
                tailing_cond_followed_with_elif = true;
                tailing_cond_followed_with_else = false;
            } else if (token == "else") {
                tailing_cond_followed_with_elif = false;
                tailing_cond_followed_with_else = true;
            } else {
                tailing_cond_followed_with_elif = false;
                tailing_cond_followed_with_else = false;
            }
        } else if (tailing_cond.type == IF_COND_TYPE_ELSE) {
            tailing_cond_followed_with_elif = false;
            tailing_cond_followed_with_else = false;
        } else {                // else
            error("unsupported IfCond.t:%d, should not happen", tailing_cond.type);
            printErrorLocation();
            exit(E_SHOULD_NOT_HAPPEN);
        }

        ////////////////////////////////////////////////////////////////
        if (block_ctxt == STMT_IF_BLOCK) {
            if (tailing_cond_followed_with_elif) { // if cond {} + elif cond {}
                instruct("jmp", (std::string("IF_END_")+std::to_string(if_elif_else_chain_ukey)).c_str()); // need 'end'
                instruct((tailing_cond.jz_label+':').c_str(), "");
            } else if (tailing_cond_followed_with_else) { // if cond {} + else {}
                instruct("jmp", (std::string("IF_END_")+std::to_string(if_elif_else_chain_ukey)).c_str()); // need "END:"
                instruct((tailing_cond.jz_label+':').c_str(), "");
            } else {            // if cond {} as ending
                // reuse "LXXX:" as "END:", no need jmp, and no need "END:" anymore
                instruct((tailing_cond.jz_label+':').c_str(), "");
            }

        } else if (block_ctxt == STMT_ELIF_BLOCK) {
            if (tailing_cond_followed_with_elif) { // elif cond {} + elif
                instruct("jmp", (std::string("IF_END_")+std::to_string(if_elif_else_chain_ukey)).c_str()); // need 'end'
                instruct((tailing_cond.jz_label+':').c_str(), "");
            } else if (tailing_cond_followed_with_else) { // elif cond {} + else {}
                instruct("jmp", (std::string("IF_END_")+std::to_string(if_elif_else_chain_ukey)).c_str()); // need "END:"
                instruct((tailing_cond.jz_label+':').c_str(), "");
            } else {                                      // elif cond {} as ending
                // *THE ONLY PLACE WHERE TWO LABELS USED FOR END*, it's ok
                instruct((tailing_cond.jz_label+':').c_str(), "");
                // why another END? used for previous elif "jmp"
                instruct((std::string("IF_END_")+std::to_string(if_elif_else_chain_ukey)+':').c_str(), "");
            }

        } else if (block_ctxt == STMT_ELSE_BLOCK) {
            if (tailing_cond_followed_with_elif) { // false
            } else if (tailing_cond_followed_with_else) { // false
            } else {
                instruct((std::string("IF_END_")+std::to_string(if_elif_else_chain_ukey)+':').c_str(), ""); // TODO 'end_'+uniq_modifier
            }
        }

        ////////////////////////////////////////////////////////////////

        bool tailing_cond_is_ending_if_elif_else_chain = !tailing_cond_followed_with_elif && !tailing_cond_followed_with_else;

        if (tailing_cond_is_ending_if_elif_else_chain) {
            // clean m_stmt_if_cond
            print("clean m_stmt_if_cond[%d]", if_cond_key);
            m_stmt_if_cond.erase(if_cond_key);
            popCtxtStackTill(STMT_IF);
        }

        goto handleRCB_common;

    } else if (block_ctxt == STMT_WHILE_BLOCK) {
        // `break }` with '}' as last char of input, will come here
        // due to all input been parsed, we should not in any block
        // so use m_lcb_count as key directly.
        int key = m_lcb_count;
        while(key >= 0 && (m_stmt_while_cond.find(key) == m_stmt_while_cond.end())) --key;
        std::vector<WhileCond>& while_conds = m_stmt_while_cond[key];
        if (while_conds.size() == 0) {
            error("no while cond found, should not happen, key:%d", key);
            printErrorLocation();
            exit(E_SHOULD_NOT_HAPPEN);
        }

        WhileCond tailing_cond = while_conds[while_conds.size()-1];
        bool gen_instruct = false; // to ensure only generate once

        if (m_mode_execute) {
            if (tailing_cond.value == 0) { gen_instruct = true; }
        } else {
            gen_instruct = true;
        }

        if (gen_instruct) {
            instruct("jmp", tailing_cond.start_label.c_str());
            instruct((tailing_cond.jz_label+':').c_str(), "");
        }

        dia("handleRCB: -:while");

        // TODO: ??? is tailing_cond.value the current condition value or value of next turn ???
        // why `tailing_cond.value != 0` in here?
        // because, if `tailing_cond.value == 0` which means we are skip to here, means
        // we should jump out the while block instead of go back again
        bool execute_loop_again = m_mode_execute && !m_stmt_loop_break_ed && tailing_cond.value != 0;
        if (execute_loop_again) {
            loop_start_pos = tailing_cond.start_pos;
        }

        popCtxtStackTill(STMT_WHILE);

        print("clean m_stmt_while_cond");
        m_stmt_while_cond.erase(key);

        m_stmt_loop_break_ed = false; // always reset after loop been consumed
        m_stmt_loop_break_wrapped_depth = 0; // always reset after loop been consumed
        dia("handleRCB: while:+");

        goto handleRCB_common;

    } else if (block_ctxt == PURE_BLOCK) {
        popCtxtStackTill(PURE_BLOCK);
        goto handleRCB_common;

    } else if (block_ctxt == FUNCTION_BLOCK) {
        popCtxtStackTill(FUNCTION_DEFINITION);
        instruct("fn_end", "");
        goto handleRCB_common;

    } else if (block_ctxt == FUNCTION_CALL) {
        popCtxtStackTill(FUNCTION_CALL);
        goto handleRCB_common;

    } else {
        ContextType ctxt = m_ctxt_stack.top();
        print("ctxt: %s", getContextTypeStr(ctxt));

        if (ctxt == STMT_DECLARE_ASSIGN_VALUE) {
            if (m_opd_stack.count() < 3) { // base + 2
                error("two opds need to form a assign statement, while %d gotten", m_opd_stack.count());
                printErrorLocation();
                exit(E_GRAMMAR);
            }

            Opd opdv = m_opd_stack.pop();
            double assign_v = _isidf(opdv)? getIdfValue(opdv.str): opdv.num;

            std::string assign_idf = _2idf(m_opd_stack.pop());
            assignValueToIdf(assign_idf, assign_v, false);
            // TODO: clean current ctxt from ctxt stack after consumed

            instruct("store", assign_idf.c_str());

            goto handleRCB_common;

        } else if (ctxt == STMT_SCOPE_DECLARE_ASSIGN) {
            if (m_opd_stack.count() < 3) { // base + 2
                error("two opds need to form a assign statement, while %d gotten", m_opd_stack.count());
                printErrorLocation();
                exit(E_GRAMMAR);
            }

            Opd opdv = m_opd_stack.pop();
            double assign_v = _isidf(opdv)? getIdfValue(opdv.str): opdv.num;

            std::string assign_idf = _2idf(m_opd_stack.pop());
            assignValueToIdf(assign_idf, assign_v, true);
            // TODO: clean current ctxt from ctxt stack after consumed

            instruct("store_local", assign_idf.c_str());

            goto handleRCB_common;

        } else if (ctxt == FUNCTION_BLOCK) {
            goto handleRCB_common;

        } else if (ctxt == FUNCTION_RETURN) { // `{return}` `{....;return}`
            // TODO: to remove
            if (m_mode_execute) {
                m_parse_pos = m_arithmetic_expression.size();
            }
            m_expect_char_types = {};
            goto handleRCB_common;

        } else if (ctxt == FUNCTION_RETURN_VALUE) { // `{....; return value }`, not ends with `;`
            // TODO: to remove
            print("TODO handle } for FUNCTION_RETURN_VALUE");
            if (m_mode_execute) {
                m_parse_pos = m_arithmetic_expression.size();
            }
            m_expect_char_types = {};
            goto handleRCB_common;

        } else {
            warn("un-specially-processed contextType: %s", getContextTypeStr(ctxt));
            goto handleRCB_common;
        }
    }

    // TODO: function (fn declare block)
    // TODO: else if (elif block)
    // TODO: else if (else block)
    // TODO: else { /*do nothing*/ }

    // common:

handleRCB_common:

    // clear scope-declared idf, so later same-depth scope will not re-use the old, wrong data
    if (m_idf_scope_declared.find(m_depth + m_lcb_count) != m_idf_scope_declared.end()) { // scope has idf scope-declared
        // 1) clear scope-declared idfs from m_idf_std::map<type1> var;
        std::unordered_map<std::string,int>& idf1map = m_idf_scope_declared[m_depth + m_lcb_count];

        for (auto it = idf1map.begin(); it != idf1map.end(); ++it) {
            std::string idf = it->first;
            print("processing idf:%s", idf.c_str());

            if (m_idf_map.find(idf) == m_idf_map.end()) {
                error("no such idf:%s found when clearing, while it exists in m_idf_scope_declared", idf.c_str());
                exit(E_SHOULD_NOT_HAPPEN);
            }

            std::unordered_map<int,double>& dv = m_idf_map[idf];
            if (dv.find(m_depth + m_lcb_count) == dv.end()) {
                error("no such dv found for current AE depth:%d, scope depth:%d for idf:%s from m_idf_map when clearning, while idf exists in m_idf_scope_declared", m_depth, m_lcb_count, idf.c_str());
                exit(E_SHOULD_NOT_HAPPEN);
            }

            dv.erase(m_depth + m_lcb_count);

            if (dv.empty()) {
                m_idf_map.erase(idf);
            }
        }

        // 2) clear scope-declared [current_scope_depth]
        m_idf_scope_declared.erase(m_depth + m_lcb_count);
    }

    // chars left, goto st_bgn
    if (m_parse_pos < m_arithmetic_expression.size()-1) {
        m_state_next_certained = ST_BGN;
    }

    pushContextBGN();
    --m_lcb_count; g_lcb_count = m_lcb_count;

    // finally, handle loop
    if (loop_start_pos != -2) {
        m_parse_pos = loop_start_pos;
        dia("handleRCB: (break) loop back to loop_start_pos");
        m_state_next_certained = ST_BGN;

        g__log__parse_pos_changed = true;
    }

    return true;
}

bool ArithmeticExpression::handleCLN() {
    if (nextChar() == '=') return true;
    error("':' only allow be part of `:=`");
    printErrorLocation();
    exit(E_GRAMMAR);
}

bool ArithmeticExpression::handleDBQ() {
    int size = m_arithmetic_expression.size();
    char c;
    int m_str_start_pos = m_parse_pos;
    while ( ++m_parse_pos < size ) {
        c = m_arithmetic_expression[m_parse_pos];
        if (c == '"') {
            int n = 0;
            int i = m_parse_pos - 1;
            while (i >= 0 && m_arithmetic_expression[i] == '\\') {
                n++;
                i--;
            }
            bool escaped = (n % 2 == 1);
            print("escaped:%d, n:%d, i:%d", escaped, n, i);
            if (!escaped) break; // ok
        }
    }

    if (m_parse_pos == size) {
        error("no ending '\"' found from %d to end", m_str_start_pos);
        printErrorLocation();
        exit(E_SYNTAX);
    }

    // string found, ignore both beginning and ending '"'
    ++m_token_idx;

    int start = m_str_start_pos+1;
    int end = m_parse_pos;      // exclusive
    std::string dbq_content = m_arithmetic_expression.substr(start, end-start);
    pushOpdStr(dbq_content);

    return true;
}

bool ArithmeticExpression::handleSLH() {
    char nc = nextChar();
    print("nc: %c", nc);
    switch (nc) {
    case '/': {                 // comment: "// ..."
        char c;
        do { c = m_arithmetic_expression[++m_parse_pos]; } while (c != '\n' && c != '\0');
        if (c == '\n') {
            ++m_ln_count;
            // for log
            g_ln_count = m_ln_count;
            int size = m_arithmetic_expression.size();
            int next_char_pos = m_parse_pos+1;
            if (next_char_pos < size) {
                g__log__cur_pos = &m_arithmetic_expression[next_char_pos];
                g__log__line_begin = &m_arithmetic_expression[next_char_pos];
                g__log__line_end = strchr(&m_arithmetic_expression[next_char_pos], '\n');
            }
        }
        m_state_next_certained = m_state_prev != ST_UPPER? m_state_prev: ST_BGN;
        return true;
    }
    case '*': {                 // comment: "/* ... */"
        int size = m_arithmetic_expression.size();
        char c;
        while (m_parse_pos < size) {
            c = m_arithmetic_expression[++m_parse_pos];
            if (c == '\n') {
                ++m_ln_count;
                // for log
                g_ln_count = m_ln_count;
                int next_char_pos = m_parse_pos+1;
                if (next_char_pos < size) {
                    g__log__cur_pos = &m_arithmetic_expression[next_char_pos];
                    g__log__line_begin = &m_arithmetic_expression[next_char_pos];
                    g__log__line_end = strchr(&m_arithmetic_expression[next_char_pos], '\n');
                }
            }
            if (c == '*' && nextChar() == '/') {
                ++m_parse_pos;
                break;
            }
        }
        m_state_next_certained = m_state_prev;
        return true;
    }
    default: {
        return handleOPR('/');
    }
    }
}

void ArithmeticExpression::pushOpdIdf(std::string idf, bool gen_instruct) {
    m_opd_stack.push({ m_token_idx, m_stmt_count, OPD_IDF, 0, idf });
    if (m_mode_instruct && gen_instruct) {
        instruct("push_idf", idf.c_str());
    }
}

void ArithmeticExpression::pushOpdIdfValue(const std::string& idf, bool gen_instruct) {
    if (m_mode_execute) {
        pushOpdNum(getIdfValue(idf), false);
    }
    if (m_mode_instruct && gen_instruct) {
        m_opd_stack.push({ m_token_idx, m_stmt_count, OPD_IDF, 0, idf }); // just a placeholder for instruction mode
        instruct("push_idv", idf.c_str());
    }
}

void ArithmeticExpression::pushOpdNum(double num, bool gen_instruct) {
    m_opd_stack.push({ m_token_idx, m_stmt_count, OPD_NUM, num, "" });
    if (m_mode_instruct && gen_instruct) {
        char num_str[32];
        snprintf(num_str, sizeof(num_str), "%g", num);
        instruct("push", num_str);
    }
}

void ArithmeticExpression::pushOpdStr(std::string str, bool gen_instruct) {
    // use std::move to avoid unnecessary string copy
    m_opd_stack.push({ m_token_idx, m_stmt_count, OPD_STR, 0, std::move(str) });
    if (m_mode_instruct && gen_instruct) {
        instruct("push_str", str.c_str()); // TODO handle str properly
    }
}

bool ArithmeticExpression::_isbase(const Opd& item) {
    return item.type == OPD_STACK_BOTTOM_BASE;
}

bool ArithmeticExpression::_isidf(const Opd& item) {
    return item.type == OPD_IDF;
}

bool ArithmeticExpression::_isnum(const Opd& item) {
    return item.type == OPD_NUM;
}

bool ArithmeticExpression::_isstr(const Opd& item) {
    return item.type == OPD_STR;
}

std::string ArithmeticExpression::_2idf(const Opd& item) {
    assert(_isidf(item));
    return item.str;
}

double ArithmeticExpression::_2num(const Opd& item) {
    if (_isidf(item)) return getIdfValue(item.str);
    if (_isnum(item)) return item.num;
    error("unsupported type:%d found for _2num", item.type);
    printErrorLocation();
    exit(E_RUN);
}

std::string ArithmeticExpression::_2str(const Opd& item) {
    assert(_isstr(item));
    return item.str;
}

// NOTE: for easier maintainance, only modify m_opd_stack when calculating, *KEEP m_opr_stack STAY*.
bool ArithmeticExpression::calculate(int opr)
{

    std::string opr_code="";
    std::string opr_args="";
    switch(opr) {
    case '(': break;
    case ')': break;

    case '+': opr_code = "add"; break;
    case '-': opr_code = "sub"; break;
    case '*': opr_code = "mul"; break;
    case '/': opr_code = "div"; break;
    case '^': opr_code = "exp"; break;

    case 'e': opr_code = "eq"; break;
    case 'a': opr_code = "and"; break;
    case 'o': opr_code = "or"; break;

    case '>': opr_code = "gt"; break;
    case '<': opr_code = "lt"; break;
    case '!': opr_code = "not"; break;

    case 'f': {
        opr_code = fni2fnn(m_opr_stack.top(-1).v);
        int fnargscnt = m_fnargscnt_stack.top();
        opr_args = std::to_string(fnargscnt);
        break;
    }
    case 'F': {
        int fnargscnt = m_fnargscnt_stack.top();
        opr_args = std::to_string(fnargscnt);
        break;
    }
    default:
        error("unsupported opr_code: <'%c',%d>", (char)opr, opr);
        printErrorLocation();
        exit(E_DEV_ERROR);
    }

    if (!opr_code.empty()) {
        instruct(opr_code.c_str(), opr_args.c_str());
    }

    ////////////////////////////////////////////////////////////////

    print("opr=<'%c',%d>", opr, opr);

    if ( '(' == opr || ')' == opr || LOWEST_PRIO_OP == opr ) {
        print("do nothing for opr='<%c %d>'", opr, opr);
        return true;
    }

    if ('f' == opr) {
        print("opr is 'f'");
        int fni = m_opr_stack.top(-1).v; // get fni

        int fnargscnt = m_fnargscnt_stack.top();
        FunctionMeta fm = m_function_meta[fni];

        print("fni=%d, fm.args_va=%d fm.args_count=%d fnargscnt=%d", fni, fm.args_va, fm.args_count, fnargscnt);

        if (fm.args_va) {
            if (fnargscnt < fm.args_count) {
                error("function: '%s' expect at least %d arguments, while %d given. (fnargscnt=%d)", fm.name, fm.args_count, fnargscnt, fnargscnt);
                printErrorLocation();
                exit(E_GRAMMAR);
            }
        } else {
            if (fnargscnt != fm.args_count) {
                error("function: '%s' expect %d arguments, while %d given. (fnargscnt=%d)", fm.name, fm.args_count, fnargscnt, fnargscnt);
                printErrorLocation();
                exit(E_GRAMMAR);
            }
        }

        if (!m_mode_execute) {
            // get stack proprly set
            for(int i=0; i<fnargscnt; ++i) m_opd_stack.pop();
            pushOpdNum(0, false); // place-holder
            goto calculate_if_opr_f_end;
        }

        // execute part
        switch(fni) {

        case FABS: {
            pushOpdNum(fabs(_2num(m_opd_stack.pop())), false);
            break;
        }
        case FMOD: {
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(fmod(l_opd, r_opd), false);
            break;
        }
        case REMAINDER: {
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(remainder(l_opd, r_opd), false);
            break;
        }
        case CEIL: {
            pushOpdNum(ceil(_2num(m_opd_stack.pop())), false);
            break;
        }
        case FLOOR: {
            pushOpdNum(floor(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ROUND: {
            pushOpdNum(round(_2num(m_opd_stack.pop())), false);
            break;
        }
        case TRUNC: {
            pushOpdNum(trunc(_2num(m_opd_stack.pop())), false);
            break;
        }

        case POW: {
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(pow(l_opd, r_opd), false);
            break;
        }
        case SQRT: {
            double opd = _2num(m_opd_stack.pop());
            if (opd < 0) {
                print("sqrt expects unsigned operand, while %f gotten", opd);
                return false;
            }
            pushOpdNum(sqrt(opd), false);
            break;
        }
        case CBRT: {
            pushOpdNum(cbrt(_2num(m_opd_stack.pop())), false);
            break;
        }
        case HYPOT: {
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(hypot(l_opd, r_opd), false);
            break;
        }
        case EXP: {
            pushOpdNum(exp(_2num(m_opd_stack.pop())), false);
            break;
        }
        case EXP2: {
            pushOpdNum(exp2(_2num(m_opd_stack.pop())), false);
            break;
        }
        case EXPM1: {
            pushOpdNum(expm1(_2num(m_opd_stack.pop())), false);
            break;
        }
        case LOG: {
            pushOpdNum(log(_2num(m_opd_stack.pop())), false);
            break;
        }
        case LOG10: {
            pushOpdNum(log10(_2num(m_opd_stack.pop())), false);
            break;
        }
        case LOG2: {
            pushOpdNum(log2(_2num(m_opd_stack.pop())), false);
            break;
        }
        case LOG1P: {
            pushOpdNum(log1p(_2num(m_opd_stack.pop())), false);
            break;
        }

        case SIN: {
            pushOpdNum(sin(_2num(m_opd_stack.pop())), false);
            break;
        }
        case COS: {
            pushOpdNum(cos(_2num(m_opd_stack.pop())), false);
            break;
        }
        case TAN: {
            pushOpdNum(tan(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ASIN: {
            pushOpdNum(asin(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ACOS: {
            pushOpdNum(acos(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ATAN: {
            pushOpdNum(atan(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ATAN2: {
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(atan2(l_opd,r_opd), false);
            break;
        }

        case SINH: {
            pushOpdNum(sinh(_2num(m_opd_stack.pop())), false);
            break;
        }
        case COSH: {
            pushOpdNum(cosh(_2num(m_opd_stack.pop())), false);
            break;
        }
        case TANH: {
            pushOpdNum(tanh(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ASINH: {
            pushOpdNum(asinh(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ACOSH: {
            pushOpdNum(acosh(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ATANH: {
            pushOpdNum(atanh(_2num(m_opd_stack.pop())), false);
            break;
        }

        case FMIN: {
            double x = _2num(m_opd_stack.pop());
            double y = _2num(m_opd_stack.pop());
            pushOpdNum(fmin(y,x), false);
            break;
        }
        case FMAX: {
            double x = _2num(m_opd_stack.pop());
            double y = _2num(m_opd_stack.pop());
            pushOpdNum(fmax(y,x), false);
            break;
        }
        case FDIM: {
            double x = _2num(m_opd_stack.pop());
            double y = _2num(m_opd_stack.pop());
            pushOpdNum(fdim(y,x), false);
            break;
        }
        case COPYSIGN: {
            double x = _2num(m_opd_stack.pop());
            double y = _2num(m_opd_stack.pop());
            pushOpdNum(copysign(y,x), false);
            break;
        }
        case ISFINITE: {
            pushOpdNum(isfinite(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ISINF: {
            pushOpdNum(isinf(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ISNAN: {
            pushOpdNum(isnan(_2num(m_opd_stack.pop())), false);
            break;
        }
        case ISNORMAL: {
            pushOpdNum(isnormal(_2num(m_opd_stack.pop())), false);
            break;
        }
        case SIGNBIT: {
            pushOpdNum(signbit(_2num(m_opd_stack.pop())), false);
            break;
        }

        case INT: {
            pushOpdNum((int)_2num(m_opd_stack.pop()), false);
            break;
        }
        case MAX: {
            int args_count = fnargscnt;
            double v = FLT_MIN;
            int opd;
            while (!m_opd_stack.empty() && args_count--) {
                opd = _2num(m_opd_stack.pop());
                if (opd > v) v = opd;
            }

            // FIXME: [2026-10-23] support checking later
            // if (args_count != 0) {
            //     error("no args found in operand stack, should not happen");
            //     return false;
            // }

            pushOpdNum(v, false);
            break;
        }
        case MIN: {
            int args_count = fnargscnt;
            double v = FLT_MAX;
            int opd;
            while (!m_opd_stack.empty() && args_count--) {
                opd = _2num(m_opd_stack.pop());
                if (opd < v) v = opd;
            }

            // if (args_count != 0) {
            //     error("no args found in operand stack, should not happen");
            //     return false;
            // }

            pushOpdNum(v, false);
            break;
        }
        case CMP: {
            if (m_opd_stack.count() < 3) { // base + 2
                error("cpm(v1,v2,v3) expects three operands, while %d left", m_opd_stack.count());
                printErrorLocation();
                exit(E_GRAMMAR);
            }
            double v3 = _2num(m_opd_stack.pop());
            double v2 = _2num(m_opd_stack.pop());
            double v1 = _2num(m_opd_stack.pop());
            double v = v1 != 0? v2: v3;
            pushOpdNum(v, false);
            break;
        }

        case PRINT: {
            // if (m_mode_instruct) break; // avoid mess up instruct

            if (m_opd_stack.empty()) { // "print()"
                printf("\n");
                break;
            }
            const Opd& opd = m_opd_stack.pop();
            if (_isidf(opd)) {
                printf("%g\n", getIdfValue(opd.str)); // current only support double
            } else if (_isnum(opd)) {
                printf("%g\n", _2num(opd));
            } else if (_isstr(opd)) {
                printf("%s\n", _2str(opd).c_str());
            } else {
                error("un-specially-processed Opd (type:%d) called by PRINT", opd.type);
            }
            break;
        }

        case PRINTF: {
            // if (m_mode_instruct) break; // avoid mess up instruct

            // TODO: to support real printf
            const Opd& opd = m_opd_stack.pop();
            if (_isidf(opd)) {
                printf("%g", getIdfValue(opd.str)); // current only support double
            } else if (_isnum(opd)) {
                printf("%g", _2num(opd));
            } else if (_isstr(opd)) {
                printf("%s", _2str(opd).c_str());
            } else {
                error("un-specially-processed Opd (type:%d) called by PRINT", opd.type);
            }
            break;
        }

        default:
            error("unsupported fni: %d", fni);
            return false;
        }

    calculate_if_opr_f_end:
        return true;

    } else if ('F' == opr) {
        int exec_begin = m_opr_stack.top(-1).v; // function exec_begin
        const std::string& fnn = m_function_declare_exec_begin_name_map[exec_begin];
        print("call self-defined function: exec_begin=%d fnn:\"%s\"", exec_begin, fnn.c_str());
        std::string scope_name_old = g_scope_name;
        g_scope_name = g_scope_name+"/"+fnn;
        call(fnn);
        g_scope_name = scope_name_old;
        return true;
    } else {

        int opd_cnt = 0;

        switch (opr) {
        case '^': {
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum( pow(l_opd,r_opd) , false); break;
        }
        case '+': {
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum( l_opd + r_opd , false); break;
        }
        case '-': {
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum( l_opd - r_opd , false); break;
        }
        case '*': {
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum( l_opd * r_opd , false); break;
        }
        case '/': {
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            if ( 0 == r_opd ) {
                error("divide 0");
                printErrorLocation();
                exit(E_RUN);
            }
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum( l_opd / r_opd, false);
            break;
        }
        case '>': {
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(l_opd > r_opd? 1: 0, false);
            break;
        }
        case '<': {
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(l_opd < r_opd? 1: 0, false);
            break;
        }
        case 'e': {             // "=="
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            print("e: l_opd=%g r_opd=%g ?=%d", l_opd, r_opd, l_opd == r_opd);
            pushOpdNum(l_opd == r_opd? 1: 0, false);
            break;
        }
        case 'a': {             // "&&" and
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(l_opd !=0 && r_opd != 0? 1: 0, false);
            break;
        }
        case 'o': {             // "||" and
            if (!m_mode_execute) { opd_cnt=2; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            Opd l = m_opd_stack.pop(); double l_opd = _isidf(l)? getIdfValue(l.str): l.num;
            pushOpdNum(l_opd !=0 || r_opd != 0? 1: 0, false);
            break;
        }
        case '!': {
            if (!m_mode_execute) { opd_cnt=1; goto calculate_else_opr_end; }
            Opd r = m_opd_stack.pop(); double r_opd = _isidf(r)? getIdfValue(r.str): r.num;
            pushOpdNum(r_opd == 0? 1: 0, false);
            break;
        }
        default: {
            error("unsupported operator='<%c %d>'", opr, opr);
            printErrorLocation();
            return false;
        }
        }

    calculate_else_opr_end:
        // emulate opr operation
        if (!m_mode_execute) {
            for(int i=0; i<opd_cnt; ++i) {
                Opd opd = m_opd_stack.top();
                print("pop opd: (%d,%d,%s,%g,\"%s\"), ", opd.token_idx, opd.stmt_count, getOpdTypeStr(opd.type), opd.num, opd.str.c_str());
                m_opd_stack.pop();
            }
            pushOpdNum(0, false);
        }

        return true;
    }
}

// bool ArithmeticExpression::call_old(const std::string function_name) {
//     if (m_function_declare_map.find(function_name) == m_function_declare_map.end()) {
//         error("no such self-defined function: \"%s\"", function_name.c_str());
//         exit(E_DEV_ERROR);
//     }

//     // TODO: m_xx vars sucks for parsing block

//     // TODO: use call_stack to remember current exec_begin
//     // switch to function exec_begin

//     int parse_pos_to_back = m_parse_pos + 1;
//     print("remember parse_pos_to_back:%d, start:\"%s\"", parse_pos_to_back, &m_arithmetic_expression[parse_pos_to_back]);

//     // jump to function
//     m_state = ST_BGN;
//     m_parse_pos = m_function_declare_map[function_name][0];
//     int end_pos = m_function_declare_map[function_name][1];

//     print("EXECUTE CODE: \"%.*s\"", end_pos - m_parse_pos, &m_arithmetic_expression[m_parse_pos]);
//     parse(end_pos);

//     // switch back when done
//     // TODO: m_xx maybe polluted
//     print("switch back to pos:%d", parse_pos_to_back);
//     m_parse_pos = parse_pos_to_back;
//     parse(-1);

//     return true;
// }

bool ArithmeticExpression::call(const std::string function_name) {
    print("function_name = %s", function_name.c_str());

    if (m_function_declare_map.find(function_name) == m_function_declare_map.end()) {
        error("no such self-defined function: \"%s\"", function_name.c_str());
        exit(E_DEV_ERROR);
    }

    // PATTERN (mode)
    if (m_mode_execute) {
        // TODO: use ArithmeticExpression recursively
        // so run state of each block is stored automatically

        int begin = m_function_declare_map[function_name].exec_begin;
        int end = m_function_declare_map[function_name].exec_end;

        // TODO: support multiple type for value part
        std::unordered_map<std::string,double> argm = {};
        std::vector<std::string>& args = m_function_declare_map[function_name].args;

        for (int i = (int)args.size() - 1; i >= 0; i--) {
            std::string& key = args[i];
            if (m_opd_stack.empty()) {
                error("function %s expects %zu args, current argv[%d] name:%s, while no operand any more", function_name.c_str() , args.size(), i, key.c_str());
                exit(E_INPUT_ERROR);
            }
            argm[key] = _2num(m_opd_stack.pop());
        }

        printnoln("exec function \"%s\" with argm: ", function_name.c_str());
        for (const auto& item : argm) {
            __print(" %s=%g", item.first.c_str(), item.second);
        }
        __print("\n");

        ArithmeticExpression fnblock(
            m_arithmetic_expression,
            getDepth()+1,
            getLCBCount(),
            getIdfMap(),        // FIXME: maybe just leak global scope idf to valid idf value pollution
            argm,
            FUNCTION_CALL,
            g__log__level
            );
        fnblock.setMeta(
            getFunctionDeclareMap(),
            getFunctionDeclareExecBeginNameMap(),
            getIdfScopeDeclared() // FIXME: maybe just leak global scope idf to valid idf value pollution
            );

        g_depth = getDepth()+1;

        if (! fnblock.parse(begin, end)) {
            exit(E_EVALUATE);
        }

        Opd *return_value_ptr = fnblock.getReturnValuePtr();
        if (return_value_ptr != NULL) {
            // TODO: now, only support num
            pushOpdNum(_2num(*return_value_ptr), false);
        }

        print("merge fnblock's outer scope reassigned map to caller's m_idf_map");
        std::unordered_map<std::string,double>& m = fnblock.getIdfOuterScopeReassignedMap();
        for (const auto& item : m) {
            assignValueToIdf(item.first, item.second, false);
        }
        dia("call: after outer scope reassigned map merge");

        --g_depth;
    }

    if (m_mode_instruct) {
        std::vector<std::string>& args = m_function_declare_map[function_name].args;
        instruct("call", (function_name + ' ' + std::to_string(args.size())).c_str());
    }

    return true;
}

void ArithmeticExpression::setMeta(
    std::unordered_map<std::string,FunctionDeclare>& function_map,
    std::unordered_map<int,std::string>& function_exec_begin_name_map,
    std::unordered_map<int, std::unordered_map<std::string,int>>& idf_scope_declared
    )
{
    m_function_declare_map = function_map;
    m_function_declare_exec_begin_name_map = function_exec_begin_name_map;
    m_idf_scope_declared = idf_scope_declared;
}

// @end_pos is exclusive

bool ArithmeticExpression::parse(int begin_pos, int end_pos)
{
    int size = m_arithmetic_expression.size();
    if (end_pos == -1) {
        if ( size == 0 ) {
            print("empty arithmetic expression");
            return true;
        }
        end_pos = size;
    }

    m_parse_pos = begin_pos;

    print("\"%.*s\"", end_pos - m_parse_pos, &m_arithmetic_expression[m_parse_pos]);
    printnoln("\u200B\n");

    g__log__cur_pos = &m_arithmetic_expression[m_parse_pos];
    g__log__line_begin = &m_arithmetic_expression[m_parse_pos];
    g__log__line_end = strchr(&m_arithmetic_expression[m_parse_pos], '\n');
    //if (g__log__line_end == NULL) g__log__line_end = strchr(&m_arithmetic_expression[m_parse_pos], '\0');

    while ( m_parse_pos < end_pos ) {
        g__log__cur_pos = &m_arithmetic_expression[m_parse_pos];
        const char& c = m_arithmetic_expression.at(m_parse_pos);

        if (c=='\n') {
            ++m_ln_count;
            g_ln_count = m_ln_count;
        }

        g__log__cur_c_newline = false;
        if (c=='\n' || g__log__parse_pos_changed) {
            int step = 0;
            if (c=='\n') {g__log__cur_c_newline = true; step = 1;}
            if(g__log__parse_pos_changed) g__log__parse_pos_changed = false; // reset after consumed
            if (m_parse_pos+1 < size) {
                g__log__cur_pos = &m_arithmetic_expression[m_parse_pos+step];
                g__log__line_begin = &m_arithmetic_expression[m_parse_pos+step];
                g__log__line_end = strchr(&m_arithmetic_expression[m_parse_pos+step], '\n');
                //if (g__log__line_end == NULL) g__log__line_end = strchr(&m_arithmetic_expression[m_parse_pos], '\0');
            }
        }
        if (g__log__cur_c_newline) {
            print("> \e[42m\\n\033[0m");
            g__log__line_content[0] = '\0';
        } else {
            print("> \033[48;2;68;68;68m%.*s\e[42m%c\033[0m\033[48;2;68;68;68m%.*s\033[0m", (int)(g__log__cur_pos - g__log__line_begin), g__log__line_begin, c, (int)(g__log__line_end - g__log__cur_pos)-1, g__log__cur_pos+1);
            if (g__log__mode_instruct_dia) {
                int len = g__log__line_end - g__log__line_begin;
                memcpy(g__log__line_content, g__log__line_begin, len);
                g__log__line_content[len] = '\0';
            }
        }

        if (g__log__mode_instruct_dia && g__log__line_end == g__log__line_begin) {
            instruct("", "");
        }

        print("c = '%c', m_parse_pos = %d, m_token_idx: %d, m_stmt_count: %d, size: %d, m_state: %s, ctxt: %s", c, m_parse_pos, m_token_idx, m_stmt_count, size, getStateStr(m_state), getContextTypeStr(m_ctxt_stack.top()));

        if ( ! handle(c) ) {
            error("failed to handle, "
                  "m_id=\"%s\", "
                  "tailing=\"%s\", pos=%d, "
                  "char='%c', raw exp=\"%s\", "
                  "state=\"%s\"",
                  m_id.c_str(),
                  &m_arithmetic_expression[m_parse_pos],
                  m_parse_pos,
                  m_arithmetic_expression[m_parse_pos],
                  m_arithmetic_expression.c_str(),
                  getStateStr(m_state)
                );
            return false;
        }

        ++m_parse_pos;

        __print("\n");
    }
    dia("parse:+");

    return handleEnd();
}

bool ArithmeticExpression::handleEnd()
{
    __print("\n");

    dia("-:handleEnd");

    // TODO: share the same ctxt logic as handleSMC

    // TODO: move all ctxt checking to bottom

    ContextType ctxt = m_ctxt_stack.top();

    print("ctxt: %s", getContextTypeStr(ctxt));

    if (ctxt == STMT_DECLARE_ASSIGN) {
        error("invalid assign statement. syntax: \"idf = ...;\"");
        printErrorLocation();
        exit(E_GRAMMAR);

    } else if (ctxt == STMT_DECLARE_ASSIGN_VALUE) {
        // at least two opd need
        if (m_opd_stack.count() < 3) {
            error("two opds need to form a assign statement, while %d gotten", m_opd_stack.count());
            printErrorLocation();
            exit(E_GRAMMAR);
        } else {
            m_expect_char_types = {};
        }

        Opd opdv = m_opd_stack.pop();
        double assign_v = _isidf(opdv)? getIdfValue(opdv.str): opdv.num;
        std::string assign_idf = _2idf(m_opd_stack.pop());
        assignValueToIdf(assign_idf, assign_v, false);
        // TODO: clean current ctxt from ctxt stack after consumed

        instruct("store", assign_idf.c_str());

    } else if (ctxt == STMT_SCOPE_DECLARE_ASSIGN) {
        if (m_opd_stack.count() < 3) { // base + 2
            error("two opds need to form a assign statement, while %d gotten", m_opd_stack.count());
            printErrorLocation();
            exit(E_GRAMMAR);
        } else {
            m_expect_char_types = {};
        }

        Opd opdv = m_opd_stack.pop();
        double assign_v = _isidf(opdv)? getIdfValue(opdv.str): opdv.num;
        std::string assign_idf = _2idf(m_opd_stack.pop());
        assignValueToIdf(assign_idf, assign_v, true);

        // TODO: clean current ctxt from ctxt stack after consumed

        instruct("store_local", assign_idf.c_str());

    } else if (ctxt == STMT_WHILE_COND) {
        print("while block not complete");
        printErrorLocation();
        syntax(ctxt);
        exit(E_GRAMMAR);

    } else if (ctxt == FUNCTION_RETURN) { // 'return$'
        m_expect_char_types = {};

    } else if (ctxt == FUNCTION_RETURN_VALUE) { // 'return $'
        m_expect_char_types = {};

    } else {
        warn("ignore context type: %s", getContextTypeStr(ctxt));
    }

    if (!m_expect_char_types.empty()) {
        dia("handleEnd");
        errornoln("all input parsed, but m_expect_char_types not empty, context = %s,", getContextTypeStr(ctxt));
        __error(" m_expect_char_types = [");

        for (const auto& item : m_expect_char_types) {
            __error("'%s', ", getCharTypeStr(item));
        }
        __error("]\n");

        printErrorLocation();
        syntax(ctxt);
        exit(E_GRAMMAR);
    }

    // handle '\0' : all input been parsed
    print("handle '\\0', all input been parsed");

    // check program terminal state
    if ( ! isOnTerminalState() ) {
        error("program in not on terminal state, current state=\"%s\"", getStateStr(m_state));
        return false;
    }

    if (m_state == ST_IDF) {
        if (m_id_spc_occurred) m_id_spc_occurred = false;
        if (!m_id.empty()) {
            if (m_id == "if" || m_id == "elif" || m_id == "else") {
                error("wrong syntax for %s statement", m_id.c_str());
                printErrorLocation();
                exit(E_GRAMMAR);
            }
        }
    }

    // check whether parenthesis matches
    if ( 0 != m_lp_count ) {
        error("open left parenthesis exists, count=%d", m_lp_count);
        syntax(ctxt);
        return false;
    }

    // check whether parenthesis matches
    if ( m_lcb_count_init != m_lcb_count ) {
        // TODO: return should handle m_lcb_count properly and should not be here
        if (m_return_stmt_exists) {/*ok*/} else {
            error("%d open left curly brace(s) still exist, should be 0", m_lcb_count);
            printErrorLocation();
            syntax(ctxt);
            return false;
        }
    }

    // fulfill m_rpn_expression using operator stack
    int top;
    while ( ! m_opr_stack.empty() && (top = m_opr_stack.top().v) != LOWEST_PRIO_OP) {
        dia("handleEnd: -:post-process");
        if (! calculate(top)) return false;
        // always pop to go on to next opr
        m_opr_stack.pop();
        dia("handleEnd: post-process:+");
    }

    // clean extra CTXT_EXP if exits
    while (m_ctxt_stack.top() == CTXT_EXP) {
        m_ctxt_stack.pop();
    }

    print("m_opd_stack.count() = %d", m_opd_stack.count());
    dia("-:handleEnd:1");

    ctxt = m_ctxt_stack.top();

    if (ctxt == STMT_DECLARE_ASSIGN_VALUE) { // `a = xxxx` but without ';' as ending char
        if (m_opd_stack.count() < 3) { // base + 2
            error("two opds need to form a assign statement, while %d gotten", m_opd_stack.count());
            printErrorLocation();
            exit(E_GRAMMAR);
        }

        Opd opdv = m_opd_stack.pop();
        double assign_v = _isidf(opdv)? getIdfValue(opdv.str): opdv.num;

        std::string assign_idf = _2idf(m_opd_stack.pop());
        assignValueToIdf(assign_idf, assign_v, false);
        // TODO: clean current ctxt from ctxt stack after consumed

        instruct("store", assign_idf.c_str());

    } else if (ctxt == FUNCTION_RETURN_VALUE) { // `return xxxx` in global scope
        if (m_opd_stack.count() >= 2) {
            m_return_value_ptr = &(m_opd_stack.top());
            // FIXME: assert failed for recursively call (eg. fib.al)
            // assert(m_return_value_ptr->stmt_count == m_stmt_count-1);
        }
    }

    print("arithmetic expression successfully parsed");
    dia("handleEnd:+");

    return true;
}
