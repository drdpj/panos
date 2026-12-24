program pwords(output);
{ Whole numbers, characters, booleans and types with a range. }
type small = -5..5; tiny = 0..200; wide = 0..60000; days = (mon, tue, wed, thu, fri);
var i, j: integer; s: small; t: tiny; w: wide; c: char; d: days; b: boolean;
  a: array [small] of tiny; m: array ['a'..'e', 1..3] of integer; h: array [days] of wide;

function gcd(a, b: integer): integer;
begin
  if b = 0 then gcd := a else gcd := gcd(b, a mod b)
end;

begin
  for i := -4 to 4 do
    if i <> 0 then write(17 div i : 4, (17 * i) mod 5 : 3);
  writeln;
  for i := -3 to 3 do write(-17 div (i * 2 + 1) : 4, abs(i) : 3, sqr(i) : 3);
  writeln;
  for i := -3 to 3 do write(i mod 8 : 2, i mod 3 : 2, odd(i) : 6);
  writeln;
  for s := -5 to 5 do a[s] := sqr(s) * 3;
  s := -5; j := 0;
  repeat j := j * 2 + a[s]; s := s + 1 until s = 5;
  writeln(j, ' ', a[s], ' ', a[-s], ' ', gcd(1071, 462));
  for c := 'a' to 'e' do for i := 1 to 3 do m[c, i] := ord(c) * i;
  writeln(m['c', 2], ' ', m['e'][3], ' ', m[succ('a'), 1]);
  for d := fri downto mon do h[d] := (ord(d) + 1) * 12000;
  writeln(h[mon], ' ', h[fri], ' ', ord(pred(wed)), ' ', ord(succ(wed)), ' ', chr(ord('A') + 7));
  t := 200; w := 60000; i := t * w; writeln(i, ' ', maxint, ' ', -maxint);
  b := (i > 5) and not (j = 3) or (t < 10); writeln(b, ' ', not b, ' ', b = (t = 200), ' ', b > false);
  writeln(1 + 2 * 3 - 4 div 2, ' ', (1 + 2) * (3 - 4), ' ', -(5 - 9) * 2, ' ', 7 - (6 - (5 - (4 - 3))));
  i := 1000000; j := i div 7; writeln(j, ' ', i - j * 7, ' ', i div 1024, ' ', -i div 1024, ' ', -i mod 1024)
end.
