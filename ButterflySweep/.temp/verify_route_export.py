"""Independently parse the public-DLL JSON/CSV output using Python's standard parsers."""
import csv
import json
import struct
import sys
from pathlib import Path

root = Path(sys.argv[1])
precision = [
    dict(mapId=100, x=-639.3701171875, y=101.11663818359375, z=217.0533447265625),
    dict(mapId=100, x=-0.125, y=118.17256927490234, z=2.7406156063079834),
    dict(mapId=100, x=1.2345678901234567, y=1e-20, z=-11.870095252990723),
]
capacity = [dict(mapId=2147483647, x=i + 0.125, y=1.2345678901234567, z=-1e-200) for i in range(32)]
for name, expected, stay, load in [('precision', precision, 5, 4), ('capacity', capacity, 86400, 120)]:
    envelope = json.loads((root / (name + '.json')).read_text(encoding='utf8'))
    assert set(envelope) == {'schemaVersion', 'data'} and envelope['schemaVersion'] == 1
    doc = envelope['data']
    assert set(doc) == {'staySeconds', 'loadSeconds', 'points'}
    assert doc['staySeconds'] == stay and doc['loadSeconds'] == load and doc['points'] == expected
    with (root / (name + '.csv')).open(newline='', encoding='utf8') as stream:
        reader = csv.DictReader(stream)
        assert reader.fieldnames == ['index', 'mapId', 'x', 'y', 'z', 'staySeconds', 'loadSeconds']
        rows = list(reader)
    assert len(rows) == len(expected)
    for i, (row, point) in enumerate(zip(rows, expected), 1):
        assert int(row['index']) == i and int(row['mapId']) == point['mapId']
        assert int(row['staySeconds']) == stay and int(row['loadSeconds']) == load
        for key in ('x', 'y', 'z'):
            assert struct.pack('d', float(row[key])) == struct.pack('d', float(point[key]))
            assert struct.pack('d', float(doc['points'][i - 1][key])) == struct.pack('d', float(point[key]))
print('PASS: independent JSON/CSV parsing, exact point order/map/timers, binary64 round-trip, 32-point capacity and decimal-point locale')
