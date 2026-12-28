import json

a = json.load(open('docs/evidence/issue-206/raw/judges-batch119-wpt.json'))
b = json.load(open('docs/evidence/issue-206/raw/judges-batch118-wpt.json'))


def strip(x):
    if isinstance(x, dict):
        return {k: strip(v) for k, v in x.items() if 'duration' not in k.lower()}
    if isinstance(x, list):
        return [strip(v) for v in x]
    return x


print('identical_modulo_duration:', strip(a) == strip(b))
print('119 summary:', a['execution_summary'])
print('118 summary:', b['execution_summary'])
