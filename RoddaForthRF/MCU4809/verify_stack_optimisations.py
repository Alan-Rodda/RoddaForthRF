from verify_threading import ThreadVM

v = ThreadVM()
for line, expected in [
    ('4660 43981 SWAP', [43981,4660]),
    ('4660 43981 65281 ROT', [43981,65281,4660]),
    ('4660 43981 NIP', [43981]),
    ('4660 43981 TUCK', [43981,4660,43981]),
    ('4660 DROP', []), ('4660 43981 +', [48641]),
]:
    v.expect(line, expected)
v.evaluate(': LP 0 5 0 DO I + LOOP ;')
v.expect('LP', [10])
v.evaluate(': PL 0 10 0 DO I + 2 +LOOP ;')
v.expect('PL', [20])
v.evaluate(': NL 0 0 5 DO I + -2 +LOOP ;')
v.expect('NL', [9])
v.evaluate(': NEST 0 3 0 DO 2 0 DO I J + + LOOP LOOP ;')
v.expect('NEST', [9])
print('PASS: stack permutations with distinct high/low bytes, DROP, addition, positive/negative +LOOP and nested loops.')
