program precords(output);
{ Records, variants, pointers and "with". }
type kind = (circle, box, line);
  shape = record
    id: integer;
    case k: kind of
      circle: (r: real; tag: char);
      box: (w, h: integer; case full: boolean of true: (ink: char); false: (dots: array [1..3] of integer));
      line: (len: 0..100)
  end;
  tree = ^node; node = record key: integer; left, right: tree end;
  point = record x, y: integer end; path = array [1..4] of point;
var s, t: shape; root: tree; p: path; q: point; i, sum: integer; list: array [1..3] of shape;

procedure insert(var t: tree; k: integer);
begin
  if t = nil then begin new(t); t^.key := k; t^.left := nil; t^.right := nil end
  else if k < t^.key then insert(t^.left, k)
  else insert(t^.right, k)
end;

procedure show(t: tree);
begin
  if t <> nil then with t^ do begin show(left); write(key : 4); show(right) end
end;

function far(a: path; b: point): integer;
begin a[1] := b; b.x := 99; far := a[1].x * 10 + a[4].y end;

procedure change(var s: shape; t: shape);
begin with s, t do begin id := id + 1; s.id := t.id end end;

begin
  s.id := 7; s.k := circle; s.r := 2.5; s.tag := 'c'; t := s; t.r := t.r * 2;
  writeln(s.r : 6 : 2, t.r : 6 : 2, t.tag, ' ', t.k = circle);
  t.k := box; t.w := 3; t.h := 4; t.full := false; t.dots[1] := 5; t.dots[3] := 6;
  writeln(t.w * t.h + t.dots[1] * t.dots[3], ' ', t.full);
  root := nil; for i := 1 to 12 do insert(root, i * 37 mod 50); show(root); writeln;
  for i := 1 to 4 do with p[i] do begin x := i; y := i * i end;
  q.x := 5; q.y := 6; writeln(far(p, q), ' ', p[1].x, ' ', q.x);
  change(s, t); writeln(s.id, ' ', t.id);
  list[1] := s; list[2] := t; list[3] := list[1]; sum := 0;
  for i := 1 to 3 do with list[i] do sum := sum * 10 + id;
  writeln(sum, ' ', list[3].r : 5 : 1);
  dispose(root)
end.
