// result: 9/8/7/6/5-4-3-2-1-0/4/3/2/1/0/
n=10;

while n > 0 {
    n = n - 1;
    printf(n);
    if n == 5 {
        i=5;
        while i>0 {
            i=i-1;
            printf("-");
            printf(i);
        }
    }
    printf("/");
}
