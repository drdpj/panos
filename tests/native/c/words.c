/* arithmetic with words */
int shows;
show(name, value)
char *name;
int value;
{
    printf("%s=%d ", name, value);
    if (++shows % 8 == 0) printf("\n");
}
int id(n) int n; { return n; }
main()
{
    int a, b, i;
    unsigned u, v;
    a = id(-17); b = id(5);
    show("add", a + b); show("sub", a - b); show("mul", a * b); show("div", a / b); show("mod", a % b);
    show("div2", b / a); show("mod2", b % a); show("neg", -a); show("not", ~a); show("lnot", !a);
    show("and", a & 60); show("or", a | b); show("xor", a ^ b); show("shl", b << 3); show("shr", 1000 >> b);
    show("shr2", id(1000) >> 2); show("m8", id(77) % 8); show("d8", id(-77) / 8); show("shv", id(3) << id(4));
    u = id(100); v = id(7);
    show("udiv", u / v); show("umod", u % v); show("umul", u * v); show("u8", u / 8); show("um8", u % 8);
    u = id(-1);
    show("ubig", u > 5); show("sbig", (int) u > 5); show("udm", u % 10); show("ud", u / 1000);
    i = 5; i += 3; i -= 1; i *= 6; i /= 4; i %= 7; show("asg", i);
    i <<= 4; i |= 3; i &= 0x32; i ^= 0xFF; i >>= 1; show("asg2", i);
    show("post", i++); show("pre", ++i); show("postd", i--); show("pred", --i);
    show("cmp", (a < b) + 2 * (a > b) + 4 * (a <= b) + 8 * (a >= b) + 16 * (a == b) + 32 * (a != b));
    show("cond", a > b ? 1 : b > 3 ? 2 : 3); show("comma", (a = 4, a + 1));
    show("logic", (a && b) + 2 * (a || 0) + 4 * (0 && b) + 8 * !(a && 0));
    show("deep", ((a + b) * (a - b) - (b + 3) * (a + 7)) * ((a + 1) * (b + 2) - (a + 3) * (b + 4)));
    show("deepd", ((a * 100) / (b + 1)) % ((b * 7) / (a - 1)) + ((a << b) >> (b - 2)));
    show("max", 0x7FFFFFFF); show("min", -2147483647); show("oct", 0777); show("chr", 'A');
    printf("\n");
}
