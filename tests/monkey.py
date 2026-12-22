"""a script of random knobs, buttons, keys and MIDI: monkey.py SEED SECONDS"""
import random, sys
random.seed(int(sys.argv[1])); t = 100; end = int(sys.argv[2]) * 1000
while t < end:
    t += random.randint(5, 120); r = random.random()
    if r < .35: print(t, 'enc', random.randint(0, 6), random.choice([-9, -3, -2, -1, 1, 2, 3, 12]))
    elif r < .65: print(t, 'btn', random.randint(0, 13))
    elif r < .9: print(t, 'keys', random.choice([0, 1 << random.randint(0, 26), 1 << random.randint(0, 26) | 1 << random.randint(0, 26)]))
    else: print(t, 'midi', random.choice(['0x90', '0x80', '0xB0', '0xE0']), random.randint(0, 127), random.randint(0, 127))
print(t, 'end')
