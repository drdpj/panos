/* real numbers. Acorn's back end rounds a negative one down where C cuts it off, and its library writes %g in
   its own way, so neither is here */
#include "math-h"
double half(x) double x; { return x / 2; }
float third(x) float x; { return x / 3; }
int whole(x) double x; { return x; }
double mean(a, b, n) double a; float b; int n; { return (a + b) / n; }
main()
{
    double a, b; float f; int i;
    a = 10; b = 2.5; f = 0.1;
    printf("%f %f %f %f\n", a + b, a - b, a * b, a / b);
    printf("%f %f %d %d\n", half(a), third(9.0), whole(7.9), whole(0.5));
    printf("%d%d%d%d%d%d\n", a > b, a < b, a >= b, a <= b, a == b, a != b);
    printf("%f %d\n", mean(1.0, 2.0, 2), (int) (a * f + 0.5));
    i = 7; a = i; a += i; a *= 0.5; b = -a; i = b; printf("%f %f %d\n", a, b, i);
    printf("%.3f|%8.2f|%-8.2f|%e|%g\n", 3.14159265, 2.5, 2.5, 12345.678, 2.5);
    printf("%.6f %.6f %.6f\n", sqrt(2.0), sin(1.0), cos(1.0));
    printf("%.6f %.6f %.6f %.6f\n", exp(1.0), log(10.0), atan(1.0), pow(2.0, 10.0));
    if (a && !(a < 3)) printf("yes\n");
    for (a = 0, i = 0; i < 1000; i++) a += 0.001; printf("%.9f\n", a);
    printf("%f %f\n", ((a + 1) * (a + 2)) / ((a + 3) - (a + 4) * (a + 5)), fabs(-2.5));
    printf("%d %d\n", floor(2.7), ceil(2.2));
}
