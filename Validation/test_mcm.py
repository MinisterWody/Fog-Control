import json, configparser, pathlib
root=pathlib.Path(__file__).resolve().parents[1]
cfg=json.loads((root/'MCM/Config/FogControl/config.json').read_text(encoding='utf-8'))
assert cfg['minMcmVersion']==2
# Main page ordering
sections=[x['text'] for x in cfg['content'] if x.get('type')=='section']
assert sections==['General','Weather Filtering','Diagnostics'],sections
assert [p['pageDisplayName'] for p in cfg['pages']]==['Exterior Fog','Interior Fog']
for page in cfg['pages']:
    c=page['content']
    sections=[x['text'] for x in c if x.get('type')=='section']
    assert sections==['Control','Main Fog','Distance Shaping','Height Fog','Height Shaping'],sections
    labels=[x.get('text') for x in c]
    a=labels.index('Fog Start'); b=labels.index('Fog End'); d=labels.index('Fog Distance'); p=labels.index('Fog Buildup')
    assert a<b<d<p
    en=next(x for x in c if x.get('text')=='Enable')
    assert en.get('groupControl')==1
    for x in c:
        if x is en or x.get('text')=='Control': continue
        assert x.get('groupCondition')==1
ids=[]
for x in cfg['content']:
    if 'id' in x: ids.append(x['id'])
for page in cfg['pages']:
    for x in page['content']:
        if 'id' in x: ids.append(x['id'])
assert len(ids)==29 and len(set(ids))==29
assert 'fFarOffset:Exterior' in ids and 'fFarOffset:Interior' in ids
ini=configparser.ConfigParser(); ini.optionxform=str; ini.read(root/'MCM/Config/FogControl/settings.ini')
assert ini['Exterior']['fFarOffset']=='0.0' and ini['Interior']['fFarOffset']=='0.0'
assert ini['General']['iDebugLog']=='1'
print('PASS: 1.0 MCM layout/IDs/defaults match the approved Fog End placement and established organization')
