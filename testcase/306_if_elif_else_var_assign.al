// result: 012311

a=1;
b=1;

x = 0;

printf(x);

if a {
    x = 1;
    printf(x);

    if (b) {
        x := 2;

        printf(x);

        if 1 {
            x := 3;

            printf(x);
        }

    } else {
        x := 4;

        printf(x);
    }

    printf(x);

} else {
    printf(x);
}

printf(x);
