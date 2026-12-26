"""Validate embedded catalogs: IDs, nonempty values, placeholders and Qt dialog maps."""
import json
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]

def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise AssertionError(f'Duplicate key: {key}')
        result[key] = value
    return result

catalogs = {p.stem: json.loads(p.read_text(encoding='utf-8'), object_pairs_hook=unique_object)
            for p in (root / 'src/qt/i18n').glob('*.json') if p.name != 'languages.json'}
registry = json.loads((root / 'src/qt/i18n/languages.json').read_text(encoding='utf-8'))['languages']
codes = [entry['code'] for entry in registry]
assert len(codes) == 13 and len(set(codes)) == 13
assert set(codes) == set(catalogs)
english_names = [entry['englishName'] for entry in registry]
assert codes == ['de', 'en', 'es', 'fr', 'it', 'nl', 'pl', 'pt_BR', 'ru', 'zh_CN', 'zh_TW', 'ja', 'ko']
assert next(entry['englishName'] for entry in registry if entry['code'] == 'pt_BR') == 'Portuguese'
for entry in registry:
    assert entry['name'] == catalogs[entry['code']]['name']
resource = (root / 'src/qt/translations.qrc').read_text()
for filename in [code + '.json' for code in codes] + ['languages.json']:
    assert f'i18n/{filename}' in resource
english = catalogs['en']['strings']
placeholders = lambda value: sorted(re.findall(r'%(?:[1-9][0-9]*|n)', value))
for language, catalog in catalogs.items():
    assert catalog['language'] == language
    assert catalog['name'].strip()
    assert set(catalog['strings']) == set(english), language
    for key, text in catalog['strings'].items():
        assert isinstance(text, str) and text.strip(), (language, key)
        assert placeholders(text) == placeholders(english[key]), (language, key)
    for context in catalog.get('qt', {}).values():
        for source, translated in context.items():
            assert translated and placeholders(source) == placeholders(translated)
source = (root / 'src/qt/qt_window.cpp').read_text(encoding='utf-8')
keys = re.findall(r'uiText\("([^"\n]+)"\)', source)
keys += re.findall(r'localized\(new \w+, "([^"\n]+)"\)', source)
for key in keys:
    assert key in english, key
print(f'Validated {len(catalogs)} catalogs, {len(english)} UI strings')
