/* the library: files */
#include "stdio-h"
FILE *fopen();
main()
{
    FILE *f; int c, i; char line[80];
    f = fopen("scratch-tmp", "w"); if (!f) { printf("no file\n"); exit(1); }
    for (i = 0; i < 200; i++) fprintf(f, "line %d\n", i);
    putc('z', f); fclose(f);
    f = fopen("scratch-tmp", "r"); i = 0;
    while ((c = getc(f)) != EOF) i += c;
    printf("%d %d\n", i, feof(f) != 0); rewind(f);
    fgets(line, 80, f); printf("%s", line); fgets(line, 5, f); printf("%s\n", line);
    fseek(f, 100, 0); fgets(line, 80, f); printf("%s", line); fclose(f);
    printf("%d\n", fopen("not-there", "r") == NULL);
    putchar('o'); putc('k', stdout); puts("!"); fprintf(stderr, "error\n");
}
