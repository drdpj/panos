/* the library: texts, numbers in texts and memory */
char *malloc();
main(argc, argv) int argc; char **argv;
{
    char a[40], b[40], *p; int i, j; double d; float f; char c;
    strcpy(a, "Panos"); strcat(a, " 1.40"); printf("%s %d\n", a, strlen(a));
    strncpy(b, a, 5); b[5] = 0; strncat(b, "XYZ", 2);
    printf("%s %d %d %d\n", b, strcmp("abc", "abd") < 0, strcmp(a, a), strncmp("abc", "abd", 2));
    printf("%5d|%-5d|%05d|%x|%o|%u|%c|%%|%s|%.2s|%6s|%-6s|\n", 42, 42, 42, 255, 8, 7, 'q', "s", "abc", "ab", "ab");
    printf("%*d|%d\n", 6, 12, -5);
    sprintf(a, "%d+%d=%d", 2, 3, 5); printf("%s\n", a);
    i = sscanf("12 34 hello 2.5 x", "%d %d %s %f %c", &i, &j, b, &f, &c); printf("%d %d %s %f %c\n", i, j, b, f, c);
    printf("%d %d %f\n", atoi("123"), atoi("-7x"), atof("2.75"));
    p = malloc(10); strcpy(p, "heap"); printf("%s\n", p); free(p);
    printf("%c %c\n", toupper('a'), tolower('Q'));
    printf("%d %s\n", argc, argc > 1 ? argv[1] : "none");
}
