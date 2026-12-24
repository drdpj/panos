program preals(output);
{ Real numbers. }
const pi = 3.14159265358979; tiny = 1e-20; minus = -pi;
var x, y, t: real; i: integer; a: array [0..4] of real;

function power(x: real; n: integer): real;
begin if n = 0 then power := 1 else if odd(n) then power := x * power(sqr(x), n div 2) else power := power(sqr(x), n div 2) end;

function area(function f(x: real): real; a, b: real): real;
var i: integer; s: real;
begin s := 0; for i := 1 to 100 do s := s + f(a + (i - 0.5) * (b - a) / 100); area := s * (b - a) / 100 end;

function cube(x: real): real; begin cube := x * x * x end;

begin
  x := 7; y := x / 2; writeln(x : 6 : 2, y : 6 : 2, 7 / 2 : 6 : 2, x - y * 2 : 6 : 2, -y : 6 : 2);
  for i := -3 to 3 do write(round(i + 0.5) : 3, trunc(i - 0.25) : 3, round(i * 1.3) : 3); writeln;
  writeln(sqrt(2) : 12 : 9, sin(1) : 12 : 9, cos(1) : 12 : 9, arctan(1) * 4 : 12 : 9, ln(10) : 12 : 9, exp(1) : 12 : 9);
  writeln(power(1.5, 10) : 10 : 5, ' ', power(2, 100) : 14, ' ', abs(minus) : 8 : 5, ' ', sqr(1.5) : 5 : 2, tiny * 2);
  writeln(area(cube, 0, 2) : 8 : 4); i := 4; t := x; x := y; y := t; writeln(x : 5 : 2, y : 5 : 2, x < y, x = 3.5, y >= 7, x <> y, i > x);
  for i := 0 to 4 do a[i] := i / 4; x := 0; for i := 4 downto 0 do x := x * 0.5 + a[i]; writeln(x : 9 : 6);
  x := maxint; writeln(x : 14 : 1, x - 1 : 14 : 1, trunc(x / 2) = maxint div 2, trunc(-x / 2))
end.
