int g;
int add(a, b)
int a, b;
{
    return a + b;
}
main()
{
    int i;
    i = 3;
    while (i < 10) {
        g = add(i, 2);
        i++;
    }
    if (g == 11 && i > 2) printf("%d\n", g);
}
