"""Build a self-contained local WebHID page from the reviewed assets."""
from pathlib import Path
import base64
import json

base = Path(__file__).resolve().parents[1]
source = base / 'driver'
files = [base / 'via' / (name + '-custom.json') for name in ('nut65', 'nut65cu')]
files.extend(base / 'output/pdf' / f'NUT65-Open-{lang}.pdf' for lang in ('en','zh'))
assets = {}
for path in files:
    data = path.read_bytes()
    if path.suffix == '.pdf':
        assert data.startswith(b'%PDF-') and data.rstrip().endswith(b'%%EOF')
    else:
        spec = json.loads(data)
        assert spec['matrix'] == {'rows': 6, 'cols': 15}
        assert int(spec['vendorId'], 16) == 0x342d
        assert int(spec['productId'], 16) == (0xe545 if path.stem.startswith('nut65cu') else 0xe51a)
    assets[path.name] = base64.b64encode(data).decode('ascii')

page = (source / 'page.html').read_text()
for name in ['studio.css', 'mapping.css', 'macros.css', 'language.js', 'en', 'en-page', 'protocol.js', 'keycodes.js', 'macros.js',
             'editor.js', 'via.js', 'mapping.js', 'files.js', 'lights.js', 'assets', 'defaults', 'defaults-v4', 'defaults-v10', 'defaults-v9']:
    marker = '{{' + name + '}}'
    assert page.count(marker) == 1
    if name == 'assets':
        content = json.dumps(assets)
    elif name in ('en', 'en-page', 'defaults', 'defaults-v4', 'defaults-v10', 'defaults-v9'):
        content = (source / (name + '.json')).read_text().strip()
    else:
        content = (source / name).read_text()
        if name.endswith('.js'):
            assert '</script' not in content.lower()
    page = page.replace(marker, content)
data = page.encode()
assert len(data) < 20_000_000
(base / 'NUT65.html').write_bytes(data)
print('NUT65.html', len(data), 'bytes, embedded:', ', '.join(assets))
