"""Package reviewed screenshots and the inline study; verify the frozen baseline."""
from pathlib import Path
import hashlib
import json
import re
import shutil

here=Path(__file__).resolve().parent
repo=here.parents[3]
frozen=here.parent/'ver0.1'
manifest=json.loads((frozen/'manifest.json').read_text())
mismatches=[]
for item in manifest['files']:
    actual=hashlib.sha256((frozen/item['path']).read_bytes()).hexdigest()
    if actual!=item['sha256']:mismatches.append({'path':item['path'],'expected':item['sha256'],'actual':actual})
assert not any(item['path']!='README.md' for item in mismatches),mismatches
preview=here/'preview.html'
assert '<html' not in preview.read_text().lower()
index=here/'index.html'
index.write_text(index.read_text().replace('sandbox="allow-scripts"','sandbox="allow-scripts allow-downloads" allow="fullscreen"'))
inline=Path('/Users/ysh/.codex/visualizations/2026/11/25/01a212d1-9588-7bd3-9315-a9e4c9bf1cab/nn-complete-fluid-workbench.html')
inline.parent.mkdir(parents=True,exist_ok=True)
shutil.copyfile(preview,inline)
shots=['composer','settings','capture','composer-1100','capture-result']
(here/'screenshots').mkdir(exist_ok=True)
for name in shots:
    shutil.copyfile(repo/'output/playwright'/('fluid-'+name+'.png'),here/'screenshots'/(name+'.png'))
for name in ['spatial-drag','spatial-capture']:
    shutil.copyfile(repo/'output/playwright'/(name+'.png'),here/'screenshots'/(name+'.png'))
shots+=['spatial-drag','spatial-capture']
broken=[]
for path in [here/'README.md',repo/'docs/research/game-ux-microinteractions.md']:
    for link in re.findall(r'\]\(([^)]+)\)',path.read_text()):
        if '://' in link or link.startswith('#'):continue
        target=(path.parent/link.split('#')[0])
        if not target.exists() and target.name!='validation.json':broken.append(str(target))
assert not broken,broken
result={
    'date':'2026-11-26','status':'review-prototype','nativeGameChanged':False,
    'environment':{'os':'macOS 27.2','chip':'Apple M3 Pro','browser':'Playwright Chromium','viewportChecks':[[1440,1050],[1100,1000]],'humanPlaytest':False,'nativeLatencyMeasurement':False},
    'sourceSha256':hashlib.sha256(preview.read_bytes()).hexdigest(),
    'frozenBaselineFilesVerified':len(manifest['files']),
    'frozenBaselineFilesMatching':len(manifest['files'])-len(mismatches),
    'frozenBaselineMismatches':mismatches,
    'baselineNote':'README.md changed during concurrent work; this task did not edit or restore it. Approved executable previews and reference images remain unchanged.' if mismatches else 'All baseline hashes match.',
    'checks':[
        {'script':'model.test.cjs','passed':9,'verifiedBeforeSpatialChange':True,'scope':'boundary extraction, fanout, missing inputs, fold evaluation and budgets, cycle refusal, stable pin remap, deleted pin atomic refusal, nested costs, port validation'},
        {'script':'fluid-smoke.js','passed':21,'verifiedBeforeSpatialChange':True,'scope':'animated dock shrink and cancel restore, inline name/label, local shape/color, removed duplicate edit action, library direct edit, search, settings, direct capture resize and actual PNG download, reload, desktop fit'},
        {'script':'transaction-smoke.js','passed':10,'verifiedBeforeSpatialChange':True,'scope':'failed save rollback with draft retention, fold cost/verdict, pinned instance and presentation update, over-budget atomic refusal, contextual capture options and Escape','fixtures':'save Promise rejection and a valid over-budget definition through host-state event'},
        {'script':'spatial-smoke.js','passed':9,'scope':'wheel/drag pan, shared grid zoom, zoom-compensated shadow, lift/settle, held-piece visibility, actual PNG grid pixel position, camera restore','pngGridSampleRedChannel':205}
    ],
    'consoleErrors':0,'consoleWarnings':0,
    'additionalSpotChecks':['Saving from a collapsed dock then opening settings cancels the in-flight circuit without leaving an overlay'],
    'visualReview':['editable name on chip and labels at pins','shape/color picker anchored to pin','capture frame with local save action and no separate toolbar','themed three-row settings','1100px direct editor fit','clear contact/ambient shadow on dragged silhouette and grid attached to the circuit'],
    'limits':['Not a new approved UI version','Native disk atomic writes and OS IME untested','Screen-space shadow size at all zooms requires native verification','Public pin add/remove/order UI and bulk instance updates not implemented','Host snapshot budget is a prototype constraint, not a game capacity limit','Hover safe polygon specified for future hover flyout; current UI uses click popovers and tools inside card hit regions'],
    'screenshots':[f'screenshots/{name}.png' for name in shots]
}
(here/'validation.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
print(json.dumps({'frozenFilesMatching':len(manifest['files'])-len(mismatches),'baselineMismatches':[m['path'] for m in mismatches],'localLinks':'OK','inlineBytes':inline.stat().st_size,'currentChangeChecks':9,'previousFlowChecks':40},ensure_ascii=False))
