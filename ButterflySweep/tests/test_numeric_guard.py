"""Real production Lua must reject non-finite HP/formula values before Execute."""
from pathlib import Path
import runpy

run = runpy.run_path(str(Path(__file__).resolve().parent.parent / '.temp/test_damage_lua.py'))['run']
count = 0
for value in ('math.huge', '-math.huge', '(0/0)'):
    for boxed in (False, True):
        literal = '{value=' + value + '}' if boxed else value
        for target in ('hp', 'formula'):
            setup = ('d.aliveProperty.hp=' + literal if target == 'hp' else
                     'B.FormulaUtility.Calculate=function()return ' + literal + ' end')
            output, state = run(setup)
            assert output.startswith('error|') and 'invalid_hp' in output and state.executed == 0, (
                target, value, boxed, output, state.executed)
            if target == 'formula':
                assert state.created == state.freed == 1
            else:
                assert state.created == 0
            count += 1
print(f'PASS: {count} primitive/boxed NaN and infinity HP/formula guards; no Execute and pooled allocations returned')
