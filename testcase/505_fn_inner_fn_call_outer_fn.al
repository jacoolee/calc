// result: /f/fi/outer
function outer() {
    printf("/outer");
}

function f() {
    printf("/f");

    function fi() {
        printf("/fi");
        outer();
    }

    fi();
}

f();
