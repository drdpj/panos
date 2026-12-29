/* files by number */
extern long lseek();
char b[80];
int shown;
show(s, n) char *s; int n; { printf("%s %d%s", s, n, ++shown % 5 == 0 ? "\n" : ", "); }
main()
{
    int f, g, n, i;
    show("creat", (f = creat("numbered-txt", 0666)) >= 3);
    show("write", write(f, "hello world\nsecond line\n", 24));
    show("close", close(f)); show("again", close(f) < 0);
    show("open", (f = open("numbered-txt", 0)) >= 3);
    for (i = 0; i < 80; i++) b[i] = 0;
    show("read", n = read(f, b, 5)); printf("[%s]\n", b);
    show("seek", (int) lseek(f, 12L, 0));
    show("read", n = read(f, b, 6)); b[6] = 0; printf("[%s]\n", b);
    show("from here", (int) lseek(f, -3L, 1)); n = read(f, b, 3); b[3] = 0; printf("%d [%s]\n", n, b);
    show("from end", (int) lseek(f, 0L, 2)); show("at end", read(f, b, 10));
    lseek(f, 20L, 0); show("short", read(f, b, 10)); show("then", read(f, b, 10));
    show("write to a reader", write(f, "x", 1) < 0);
    show("tty", isatty(f)); show("tty 1", isatty(1)); show("tty 0", isatty(0));
    close(f);
    show("missing", open("nosuch-txt", 0));
    f = open("numbered-txt", 2); show("update", f >= 3); lseek(f, 6L, 0); show("over", write(f, "WORLD", 5)); lseek(f, 0L, 0);
    n = read(f, b, 24); b[24] = 0; printf("%d [%s]\n", n, b); close(f);
    f = open("numbered-txt", 1); show("for writing", f >= 3); show("w", write(f, "HE", 2)); show("r", read(f, b, 1) < 0); close(f);
    f = open("numbered-txt", 0); n = read(f, b, 80); b[n < 0 ? 0 : n] = 0; printf("%d [%s]\n", n, b); close(f);
    write(1, "to one\n", 7); write(2, "to two\n", 7);
    show("bad", read(17, b, 1)); show("bad close", close(17)); show("bad seek", (int) lseek(17, 0L, 0));
    show("creat again", (f = creat("numbered-txt", 0)) >= 3); show("empty", close(f)); f = open("numbered-txt", 0); show("nothing", read(f, b, 9)); close(f); printf("\n");
}
