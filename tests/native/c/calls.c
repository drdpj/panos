/* Panos's own procedures */
extern int BinaryTime() asm; extern int OSByte() asm; extern int GetGlobalString() asm; extern int SetGlobalString() asm;
extern int FindOutput() asm; extern int SWriteByte() asm; extern int CloseStream() asm; extern int LoadFile() asm; extern int SaveFile() asm;
extern int Allocate() asm; extern int Deallocate() asm; extern int CardinalToString() asm;
struct { unsigned int low, high; } a, b;
main()
{
    unsigned int x, y; int c, r, s, n; char t[80]; char *p;
    BinaryTime(&a); BinaryTime(&b);  /* it is an error if the clock was never set, as on a Pi */
     printf("goes on %d\n", b.low >= a.low);
    r = OSByte(&x, &y, &c, 0, 1, 0); printf("byte %d %d\n", r, x);
    r = SetGlobalString("my$name", 7, "a value", 7); printf("set %d\n", r);
    r = GetGlobalString(t, 80, &n, "my$name", 7); t[n] = 0; printf("get %d %d %s\n", r, n, t);
    r = GetGlobalString(t, 80, &n, "no$name", 7); printf("get %x\n", r);
    s = FindOutput("p-txt", 5); SWriteByte(s, 'o'); SWriteByte(s, 'k'); printf("close %d\n", CloseStream(s));
    r = LoadFile("p-txt", 5, 80, t); printf("load %d %c%c\n", r, t[0], t[1]);
    r = Allocate(&p, 1000); p[999] = 5; printf("allocate %d %d\n", r, p[999]); printf("free %d\n", Deallocate(p));
    r = CardinalToString(t, 80, &n, 255, 16); t[n] = 0; printf("%d %s\n", r, t);
    r = CardinalToString(t, 1, &n, 255, 16); printf("%d\n", r < 0);
}
