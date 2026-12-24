program ptexts(output);
{ Texts, arrays whose size isn't known, and how things are written. }
type word = packed array [1..5] of char; table = array [1..3, 2..5] of integer;
var a, b: word; list: array [1..6] of word; t: table; i, j: integer; long: packed array [1..12] of char;

procedure sort;
var i, j: integer; w: word;
begin
  for i := 1 to 5 do for j := 6 downto i + 1 do
    if list[j] < list[j - 1] then begin w := list[j]; list[j] := list[j - 1]; list[j - 1] := w end
end;

procedure spell(s: packed array [low..high: integer] of char);
var i: integer;
begin for i := high downto low do write(s[i]); s[low] := '*'; writeln(s[low], ' ', low, high) end;

function total(var q: array [a..b: integer; c..d: integer] of integer): integer;
var i, j, n: integer;
begin n := 0; for i := a to b do for j := c to d do n := n + q[i, j]; q[a, c] := -1; total := n end;

procedure double(q: array [a..b: integer; c..d: integer] of integer);
var i: integer;
begin for i := a to b do q[i, d] := 100; writeln(total(q), ' ', q[a, c]) end;

procedure greet(w: word); begin writeln('<', w, '>'); w[1] := 'J' end;

begin
  a := 'hello'; b := a; b[1] := 'c'; writeln(a, b, a = b, a > b, a <= 'hallo', b <> 'cello');
  list[1] := 'pear '; list[2] := 'apple'; list[3] := 'fig  '; list[4] := 'plum '; list[5] := 'grape'; list[6] := 'date ';
  sort; for i := 1 to 6 do write(list[i], ' '); writeln;
  long := 'abcdefghijkl'; spell(long); spell(a); greet(a); greet('world'); writeln(a);
  for i := 1 to 3 do for j := 2 to 5 do t[i, j] := i * j;
  double(t); writeln(total(t), ' ', t[1, 2]);
  i := 8; j := 3; writeln(a : 3, a : 9, 'x' : i, 'xyz' : 2, 42 : j, 12345 : j, true : 7, false : 2, '''' : 2);
  writeln(2.5, 2.5 : 10, 2.5 : 3, 2.5 : i : j, -2.5 : 20);
  writeln(0.0 : 9, 1e-9, 1e60 : 16, 1234.5678 : 1 : 1)
end.
