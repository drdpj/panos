/* many variables and long expressions, so that registers run out */
int g1, g2, g3;
int ack(m, n) int m, n; { if (m == 0) return n + 1; if (n == 0) return ack(m - 1, 1); return ack(m - 1, ack(m, n - 1)); }
int nine(a, b, c, d, e, f, g, h, i) int a, b, c, d, e, f, g, h, i;
{ return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h + 9 * i; }
int tree(n) int n;
{
    int a, b, c, d, e;
    a = n + 1; b = n + 2; c = n + 3; d = n + 4; e = n + 5;
    return ((a + b) * (c + d) + (a - b) * (c - e)) / ((d * e) % (a + c) + ((b + e) * (a + d) - (c * (b + d)) / ((a & e) + 1)));
}
main()
{
    int i, j, k, l, m, n, a[10]; unsigned u; char c;
    printf("%d %d\n", ack(2, 5), nine(1, 2, 3, 4, 5, 6, 7, 8, 9));
    for (i = 0; i < 5; i++) printf("%d ", tree(i * 7));
    printf("\n");
    n = 0;
    for (i = 0; i < 3; i++) for (j = 0; j < 4; j++) for (k = 0; k < 5; k++) for (l = i; l < j + k; l++) { m = i * j - k * l; n += m % 7; g1 = n ^ m; g2 += g1 & 15; }
    printf("%d %d %d\n", n, g1, g2);
    for (i = 0; i < 10; i++) a[i] = (i * 7) % 10;
    for (i = 0; i < 9; i++) for (j = 0; j < 9 - i; j++) if (a[j] > a[j + 1]) { k = a[j]; a[j] = a[j + 1]; a[j + 1] = k; }
    for (i = 0; i < 10; i++) printf("%d ", a[i]);
    printf("\n");
    k = a[a[3]]; a[k] = a[a[2] + a[1]] + a[9 - a[4]] * a[a[5]]; printf("%d\n", a[k]);
    u = 1; for (i = 0; i < 40; i++) { u = u * 1103515245 + 12345; c = u >> 16; n += c; } printf("%u %d\n", u, n);
    i = 5; j = i++ + 2 * i--; printf("%d\n", i); k = (i > 3) + (j < 2) * 2; printf("%d\n", k);
    n = 1; n <<= 3; n = n << (n - 5) >> 2; printf("%d\n", n);
    g3 = 7; g3 *= g3; g3 -= g3 / 5; g3 %= 11; printf("%d %d\n", g3, -g3 / 2);
}
