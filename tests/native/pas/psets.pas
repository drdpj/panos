program psets(output);
{ Sets. }
type colour = (red, green, blue, white); paint = set of colour; digits = set of 0..99;
var p, q: paint; d, e: digits; letters: set of char; c: char; i, n: integer; k: colour;

function count(d: digits): integer;
var i, n: integer;
begin n := 0; for i := 0 to 99 do if i in d then n := n + 1; d := []; count := n end;

procedure sieve(var primes: digits);
var i, j: integer;
begin
  primes := [2..99];
  for i := 2 to 9 do if i in primes then begin
    j := i * i; while j < 100 do begin primes := primes - [j]; j := j + i end
  end
end;

begin
  p := [red, blue]; q := [blue..white]; writeln(red in p, green in p, white in p + q, white in p * q);
  writeln(p = q, p <> q, [blue] <= p, p >= [red], p * q = [blue], p - q = [red], [] <= p);
  sieve(d); n := 0; for i := 0 to 99 do if i in d then n := n + i; writeln(n, ' ', count(d), ' ', 97 in d);
  e := d * [10..30]; e := e + [50, 60..63]; for i := 0 to 99 do if i in e then write(i : 3); writeln;
  letters := ['a'..'z', 'A'..'Z', '_']; n := 0;
  for c := ' ' to '~' do if c in letters then n := n + 1; writeln(n);
  for c := '0' to 'f' do if c in ['0'..'9', 'a'..'f'] then write(c) else if c in ['A', 'Q'] then write('!'); writeln;
  i := 300; writeln(i in [1..5], ' ', -1 in [0..7], ' ', i - 296 in [1..5]);
  n := 5; e := [n..n + 3, n * 2]; writeln(count(e), ' ', [n] <= e, ' ', [n + 5..n] = []);
  p := []; for k := red to white do if not odd(ord(k)) then p := p + [k]; if p = [red, blue] then writeln('even')
end.
