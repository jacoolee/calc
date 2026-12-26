// result: /f0/fi2/g0
a=0;
function f(a) {
    printf("/f");
    printf(a);

    function fi(a) {
        printf("/fi");
        printf(a);
    }
    fi(2);
}

f(a);
printf("/g");
printf(a);
