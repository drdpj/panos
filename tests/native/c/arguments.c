/* run: arguments read "a b" c,d  -input arguments-c -force */
main(argc, argv) int argc; char *argv[];
{
    int i, c, n;
    printf("%d\n", argc); for (i = 1; i < argc; i++) printf("[%s]\n", argv[i]); printf("%d\n", argv[argc]);
    n = 0; if (argc > 1 && argv[1][0] == 'r') { while ((c = getchar()) != -1) n = n * 3 + c; printf("sum %d\n", n); }
}
