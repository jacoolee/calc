// result: 011001
a = 0;
printf(a);

if 1 {
    a = 1;
    printf(a);
    if 1 {
        a :=100;
        printf(a);
    }
} else {
    a = 2;
    printf(a);
}

printf(a);
