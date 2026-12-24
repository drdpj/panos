/* loops, jumps and switches */
char flags[8191];
int fib(n) int n; { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
int pick(n)
int n;
{
    switch (n) {
    case 1: return 10;
    case 2: n = 5;
    case 3: n++; break;
    case -4: n = 99; break;
    case 1000: return 7;
    default: n = 0;
    }
    return n;
}
main()
{
    int i, j, k, count;
    count = 0;
    for (i = 0; i <= 8190; i++) flags[i] = 1;
    for (i = 0; i <= 8190; i++)
        if (flags[i]) {
            j = i + i + 3;
            for (k = i + j; k <= 8190; k += j) flags[k] = 0;
            count++;
        }
    printf("primes %d fib %d\n", count, fib(18));
    for (i = -5; i < 5; i++) printf("%d ", pick(i));
    printf("%d\n", pick(1000));
    i = 0;
    do { if (i == 3) { i += 2; continue; } if (i > 7) break; i++; } while (i < 10);
    printf("%d\n", i);
    k = 0;
again:
    k++;
    if (k < 5) goto again;
    for (i = 0, j = 10; i < j; i++, j--) k += i * j;
    while (k > 20) k -= 7;
    printf("%d %d %d\n", i, j, k);
    { register int a, b, c, d, e, f, g; a = b = c = d = e = f = g = 0;
      for (i = 0; i < 100; i++) { a += i; b += a; c ^= b; d += c & 7; e -= d; f |= e; g += f % 13; }
      printf("%d %d %d %d %d %d %d\n", a, b, c, d, e, f, g); }
}
