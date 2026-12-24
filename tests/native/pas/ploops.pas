program ploops(output);
{ Loops and choices. }
label 1, 2;
type colour = (red, green, blue, white);
var i, j, n: integer; c: char; k: colour; b: 250..255; e: 1..9;

function name(k: colour): char;
begin case k of red: name := 'r'; green: name := 'g'; blue: name := 'b'; white: name := 'w' end end;

function pick(i: integer): integer;
begin case i of -1000: pick := 1; 0: pick := 2; 3, 4, 5: pick := 3; 7: ; 100000: pick := 4 end end;

begin
  n := 0; for i := 1 to 10 do for j := i downto 1 do n := n + j; writeln(n);
  for i := 5 to 4 do write('never'); for i := 4 downto 5 do write('never');
  for b := 250 to 255 do n := n + b; writeln(n); n := 3; for i := n to n + 2 do n := n + i; writeln(n);
  for k := red to white do write(name(k)); for k := white downto red do write(name(k)); writeln;
  writeln(pick(-1000), pick(0), pick(4), pick(5), pick(100000));
  for c := 'z' downto 'v' do case c of 'z', 'y': write('+'); 'x': write('x'); 'w': begin end; 'v': write('v') end; writeln;
  i := 100; while i > 1 do begin if odd(i) then i := 3 * i + 1 else i := i div 2; n := n + 1 end; writeln(n);
  repeat i := i * 2; if i = 8 then goto 1; j := i until i > 100;
1: writeln(i, j); i := 0;
2: i := i + 1; if i < 5 then goto 2; writeln(i);
  n := 0; for i := maxint - 2 to maxint do n := n + 1; writeln(n);
  n := 0; for e := 1 to 9 do case e of 1: n := n + 1; 2: n := n * 3; 3: n := n + 5; 4: n := n * 2; 5, 6, 7: n := n - e; 8: n := -n; 9: n := n * n end; writeln(n);
  for i := 1 to 20 do if (i mod 3 = 0) and (i mod 5 = 0) or (i = 7) then write(i : 3) else if i in [2, 4] then write('.'); writeln
end.
