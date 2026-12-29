/* the digits of real numbers */
extern char *ecvt(), *fcvt(), *gcvt();
double v[12];
main()
{
    int i, n, p, s; char b[60]; char *t;
    v[0] = 0.0; v[1] = 1.0; v[2] = -1.5; v[3] = 123.456; v[4] = 0.000123456; v[5] = 99.5; v[6] = 1e10; v[7] = 1.5e-7; v[8] = 123456789.0; v[9] = 0.5; v[10] = 2.5; v[11] = 1e20;
    for (i = 0; i < 12; i++) {
        { n = i % 2 == 0 ? 4 : 7;
            t = ecvt(v[i], n, &p, &s); printf("e%d %s %d %d  ", n, t, p, s);
            t = fcvt(v[i], n, &p, &s); printf("f %s %d %d  ", v[i] < 1e9 ? t : "long", p, s);
            gcvt(v[i], n, b); printf("g %s\n", b);
        }
    }
    more();
}
more() { char b[60]; int n; double x;
 for (x = 1.25, n = 0; n < 12; n++) { if (n % 2) printf("  "); printf("%s ", gcvt(x, 3, b)); printf("%s ", gcvt(x, 6, b)); printf("%s%s", gcvt(-x, 1, b), n % 2 ? "\n" : ""); x = x * 10.0; }
 for (x = 0.125, n = 0; n < 8; n++) { printf("%s%s", gcvt(x, 3, b), n % 4 == 3 ? "\n" : " "); x = x / 10.0; }
 x = 1.0 / 3.0; printf("%s\n", gcvt(x, 12, b)); }
