/* setjmp, and records as arguments */
#include "setjm-h"
jmp_buf place;
struct big { int a[5]; char c; } one;
int total(b, n) struct big b; int n; { int i, t; t = n + b.c; for (i = 0; i < 5; i++) t += b.a[i]; b.a[0] = 9; return t; }
deep(n) int n; { if (n == 0) longjmp(place, 5); deep(n - 1); }
main()
{
    int i; static int calls = 3; struct big *p;
    i = setjmp(place);
    if (i == 0) { printf("first\n"); deep(10); }
    printf("back %d\n", i);
    for (i = 0; i < 5; i++) one.a[i] = i + 1; one.c = 'A'; p = &one;
    printf("%d %d\n", total(one, 100), total(*p, one.a[2])); printf("%d\n", one.a[0]);
    calls++; printf("%d\n", calls); exit(3);
}
