/* fdopen, clearerr, sbrk and assert, and running another program with files open */
#include "stdio-h"
#include "asser-h"
extern FILE *fdopen(); extern char *sbrk();
main(argc, argv) int argc; char *argv[];
{
    FILE *f; int c, n; char *p, *q;
    if (argc > 1) { f = fopen("other-txt", "w"); fputs("other", f); fclose(f); printf("%s\n", argv[1]); exit(0); }
    f = fopen("rest-txt", "w"); fputs("abc\n", f); fclose(f);
    n = open("rest-txt", 0); f = fdopen(n, "r"); printf("fdopen %d\n", f != 0);
    while ((c = getc(f)) != EOF) printf("%d ", c); printf("\neof %d\n", feof(f) != 0);
    clearerr(f); printf("eof %d\n", feof(f) != 0); printf("fileno %d\n", fileno(f) == n);
    fclose(f);
    n = creat("rest-txt", 0666); f = fdopen(n, "w"); fprintf(f, "%d lines\n", 7); fclose(f);
    f = fopen("rest-txt", "r"); fgets(p = "              ", 14, f); printf("%s", p); fclose(f);
    f = fopen("rest-txt", "w"); fputs("before ", f); fflush(f); system("rest again"); fputs("after\n", f); fclose(f);
    f = fopen("rest-txt", "r"); while ((c = getc(f)) != EOF) putchar(c); fclose(f);
    p = sbrk(100); q = sbrk(100); printf("sbrk %d %d\n", (int) p != -1, p != q); p[99] = 1; q[0] = 2; printf("%d %d\n", p[99], q[0]);
    assert(1 + 1 == 2); printf("asserted\n"); fflush(stdout);
    assert(1 + 1 == 3); printf("not here\n");
}
