program pinside(output);
{ Procedures inside others, as parameters, and jumps out of them. }
label 9;
var g: integer;

procedure later(n: integer; var r: integer); forward;

function twice(function f(x: integer): integer; x: integer): integer;
begin twice := f(f(x)) end;

procedure one(p: integer);
  label 5;
  var a, b: integer;
  function add(x: integer): integer;
  begin add := x + a end;
  procedure two(q: integer);
    var c: integer;
    function deep(x: integer): integer;
    begin b := b + 1; if x = 0 then deep := a * 100 + c * 10 + p else deep := deep(x - 1) end;
    procedure leave;
    begin if q > 2 then goto 5 end;
  begin
    c := q; writeln('two', q, ' ', deep(3), ' ', twice(deep, 2), ' ', twice(add, q));
    if q < 5 then begin leave; two(q + 1) end;
    writeln('not here')
  end;
begin
  a := p + 1; b := 0; two(1);
5: writeln('out', a, b);
  if p < 2 then one(p + 1);
  writeln('back', p, a, b)
end;

procedure later;
begin if n > 0 then begin r := r + n; later(n - 1, r) end end;

function square(x: integer): integer;
begin g := g + 1; square := x * x end;

procedure each(procedure act(i: integer); n: integer);
var i: integer;
  procedure again(i: integer);
  begin act(i * 10) end;
begin
  for i := 1 to n do act(i);
  if n > 2 then each(again, n - 1)
end;

procedure show(i: integer);
begin write(i : 5); if i = 200 then goto 9 end;

begin
  g := 0; one(1); later(10, g); writeln(g); writeln(twice(square, 3), g);
  each(show, 4); writeln('never');
9: writeln('end')
end.
