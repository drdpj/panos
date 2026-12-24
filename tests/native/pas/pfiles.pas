program pfiles(output);
{ Files that are only there while the program runs. }
type rec = record a: integer; b: real; c: char end; numbers = file of integer;
var t: text; f: file of rec; g: file of char; h: file of 1..200; n: numbers; r: rec; c: char; i, j: integer; x: real;

procedure lines(var out: text; i: integer);
var inner: text; c: char;
begin
  rewrite(inner); writeln(inner, i : 4); writeln(inner, i + 1); reset(inner);
  while not eof(inner) do if eoln(inner) then begin writeln(out); readln(inner) end else begin read(inner, c); write(out, c) end
end;

procedure merge(var a, b: numbers);
begin
  while not eof(a) and not eof(b) do
    if a^ < b^ then begin write(a^ : 4); get(a) end else begin write(b^ : 4); get(b) end;
  while not eof(a) do begin write(a^ : 4); get(a) end; while not eof(b) do begin write(b^ : 4); get(b) end; writeln
end;

procedure twofiles;
var a, b: numbers; i: integer;
begin rewrite(a); rewrite(b); for i := 1 to 9 do if odd(i * i div 3) then write(a, i * 2) else begin b^ := i * 3; put(b) end; reset(a); reset(b); merge(a, b) end;

begin
  rewrite(t); for i := 1 to 3 do lines(t, i * i); write(t, 'x', 4.5); reset(t);
  while not eof(t) do begin while not eoln(t) do begin read(t, c); write(c) end; readln(t); write('$') end; writeln;
  rewrite(f); for i := 1 to 40 do begin r.a := i; r.b := i / 2; r.c := chr(64 + i mod 26); write(f, r) end;
  reset(f); i := 0; x := 0; while not eof(f) do begin i := i + f^.a; x := x + f^.b; c := f^.c; get(f) end; writeln(i, x : 8 : 2, c);
  rewrite(h); write(h, 5, 7, 200); reset(h); i := 0; while not eof(h) do begin i := i + h^; get(h) end; writeln(i);
  rewrite(g); write(g, 'a', 'b'); reset(g); read(g, c); writeln(c, g^, eof(g)); twofiles; twofiles;
  rewrite(t); writeln(t, ' 12 -7', 3.25, ' 1e3'); writeln(t); writeln(t, '99 bottles'); reset(t);
  read(t, i, j, x); write(i, j, x : 6 : 2); read(t, x); writeln(x : 8 : 1); read(t, i); read(t, c, c); writeln(i, c, t^);
  rewrite(t); reset(t); writeln(eof(t)); rewrite(n); reset(n); writeln(eof(n))
end.
