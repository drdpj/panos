/* arrays, records and pointers. Acorn's back end gives an array of records too little room, so here
   it has more records than are used */
struct node { int value; char tag; short small; double real; struct node *next; char name[6]; };
struct pair { int a, b; };
struct node pool[20];
struct pair table[3] = { { 1, 2 }, { 3, 4 }, { 5, 6 } };
int grid[3][4];
char *words[] = { "zero", "one", "two", 0 };
char text[] = "hello";
short shorts[4] = { -1, 2, -3, 4 };
double reals[2] = { 1.5, 2.25 };
float floats[2] = { 0.5, 3.0 };
int *where = &grid[1][2];
struct pair swap(p) struct pair p; { struct pair q; q.a = p.b; q.b = p.a; return q; }
int sum(p, n) int *p; int n; { int t; t = 0; while (n--) t += *p++; return t; }
int apply(f, x) int (*f)(); int x; { return (*f)(x); }
int twice(x) int x; { return x + x; }
main()
{
    struct node *p, *list; struct pair r; int i, j; char *s, buffer[20]; unsigned char c; short h;
    list = 0;
    for (i = 0; i < 5; i++) {
        p = &pool[i]; p->value = i * i; p->tag = 'a' + i; p->small = -i; p->real = i / 2.0;
        p->next = list; p->name[0] = 'n'; p->name[1] = '0' + i; p->name[2] = 0; list = p;
    }
    for (p = list; p; p = p->next) printf("%d%c%d%s %f|", p->value, p->tag, p->small, p->name, p->real);
    printf("\n%d %d\n", sizeof(struct node) > 0, (int) (&pool[3] - &pool[1]));
    for (i = 0; i < 3; i++) for (j = 0; j < 4; j++) grid[i][j] = i * 10 + j;
    printf("%d %d %d %d\n", *where, grid[2][3], sum(grid, 12), sum(grid[1], 4));
    r = swap(table[1]); printf("%d %d %d\n", r.a, r.b, table[2].b);
    table[0] = r; printf("%d %d\n", table[0].a, table[0].b);
    for (i = 0; words[i]; i++) printf("%s ", words[i]);
    printf("%s %d %d %d %f %f\n", text, sizeof text, shorts[0], shorts[2], reals[1], floats[1]);
    s = buffer; for (i = 0; text[i]; i++) *s++ = text[i] - 32; *s = 0; printf("%s %d\n", buffer, s - buffer);
    c = 250; c = c + 10; h = 32767; h++; printf("%d %d\n", c, h);
    c = 'x'; s = &c; printf("%c %d\n", *s, *s == c);
    printf("%d %d\n", apply(twice, 21), apply(twice, 0));
    s = text; printf("%c%c%c\n", *s++, 'z', *s); *s = 'E'; printf("%s\n", text);
    p = pool; (p + 2)->value += 100; p[2].value++; ++p; printf("%d %d\n", pool[2].value, p->value);
    i = 3; grid[1][i--] = 77; printf("%d %d\n", grid[1][3], i);
}
