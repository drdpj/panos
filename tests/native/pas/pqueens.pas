program pqueens(output);
{ Eight queens, and a table of words in lists. }
const size = 8; prime = 97;
type list = ^cell; cell = record name: packed array [1..4] of char; count: integer; next: list end;
var column: array [1..size] of integer; row, up, down: set of 0..32; found: integer; table: array [0..96] of list; i, longest: integer; w: packed array [1..4] of char; seed: integer;
procedure place(n: integer);
var r, i: integer;
begin
  for r := 1 to size do if not (r in row) and not (r + n in up) and not (r - n + size in down) then begin
    column[n] := r; row := row + [r]; up := up + [r + n]; down := down + [r - n + size];
    if n = size then begin found := found + 1; if found <= 2 then begin for i := 1 to size do write(column[i] : 2); writeln end end else place(n + 1);
    row := row - [r]; up := up - [r + n]; down := down - [r - n + size]
  end
end;
function random(n: integer): integer; begin seed := (seed * 1103 + 12345) mod 65536; random := seed div 8 mod n end;
procedure enter;
var h, i, n: integer; p: list; done: boolean;
begin
  h := 0; for i := 1 to 4 do h := (h * 31 + ord(w[i])) mod prime;
  p := table[h]; n := 0; done := false;
  while (p <> nil) and not done do if p^.name = w then begin p^.count := p^.count + 1; done := true end else begin p := p^.next; n := n + 1 end;
  if not done then begin new(p); with p^ do begin name := w; count := 1; next := table[h] end; table[h] := p end;
  if n > longest then longest := n
end;
begin
  row := []; up := []; down := []; found := 0; place(1); writeln(found);
  for i := 0 to 96 do table[i] := nil; longest := 0; seed := 1;
  for i := 1 to 2000 do begin w[1] := chr(97 + random(5)); w[2] := chr(97 + random(5)); w[3] := chr(97 + random(5)); w[4] := chr(97 + random(5)); enter end;
  writeln(longest); found := 0; for i := 0 to 96 do while table[i] <> nil do begin found := found + sqr(table[i]^.count); table[i] := table[i]^.next end; writeln(found)
end.
