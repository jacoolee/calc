// result: /f/fi/overwritten-outer
function outer() {
    printf("/outer");
}

function f() {
    printf("/f");

    function outer() {
        printf("/overwritten-outer");
    }

    function fi() {
        printf("/fi");
        outer();
    }

    fi();
}

f();
