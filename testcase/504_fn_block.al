// result: 0123210
x=0;
printf(x);
function f1() {
    x:=1;
    printf(x);

    if 1 {
        x:=2;
        printf(x);

        function f2() {
            x:=3;
            printf(x);
        }

        f2();
        printf(x);

    }
    printf(x);
}

f1();
printf(x);
