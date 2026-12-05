#!/usr/bin/env python3
"""Writes AP-1, the example of Demonstration K (REQ-CHAT-20261128-050).

    PYTHONPATH=python RESONANT_PYTHON_MODULE_DIR=build/debug/src/python \
        python3 tools/demo/make_architected_panel.py examples/matter/k-architected-panel.resonant

It starts from examples/matter/f-multimaterial-structure.resonant (its materials and processes), writes the
graded panel AP-1 (architecture ap-graded), then derives its two alternatives through the automation API as
revisions with the reason 'alternative': ap-uniform (a uniform core of the same mass) and ap-fine (the same
grading in 1 mm cells). For the flagship demonstration (REQ-CHAT-20261128-112) it adds the witness coupon
(the stack st-coupon), the structural sandwich the optimization sizes (the stack st-sandwich), the laboratory study st-joint with its two synthetic runs (examples/matter/data/k-joint-run*.csv,
computed here by the model with a stated contact resistance and labelled synthetic) and the optimization problem
ap-tradeoff. Run it from the repository root. Values marked illustrative are not those of a built
panel (docs/demos/ARCHITECTED_MATTER_DEMO.md).
"""
import json, copy, sys
sys.path.insert(0, 'python')
src = json.load(open('examples/matter/f-multimaterial-structure.resonant'))
d = copy.deepcopy(src)
d['project']['name'] = 'AP-1 architected sandwich panel'
d['project']['id'] = 'ex-fam-k'
ill = lambda v, u, why: {'value': v, 'unit': u, 'provenance': 'illustrative', 'source': 'illustrative: ' + why}
m = lambda v, u='m', prov='assumed': {'value': v, 'unit': u, 'provenance': prov}
d['scene']['objects'] = [o for o in d['scene']['objects'] if o['id'] == 'ex-fam-frame']
for o in d['scene']['objects']:
    if o['id'] == 'ex-fam-frame':
        o['name'] = 'Panel'
        o['geometry']['parameters'] = {'width': 0.2, 'depth': 0.1, 'height': 0.0122}
        # The panel's outline: the regions' extent. Hidden, so that the 3D material view and the lattice
        # drawn in the architecture's frame (at the origin) are not inside it.
        o['visible'] = False
    if o['id'] == 'ex-fam-core':
        o['geometry']['parameters'] = {'width': 0.2, 'depth': 0.1, 'height': 0.010}
a = d['extensions']['matter']['architectures'][0]
a['id'] = 'ap-graded'
a['name'] = 'AP-1: graded lattice core'
a['description'] = ('Two 1 mm aluminium skins on a 10 mm cubic lattice core printed by powder-bed fusion, densest at the skins '
                    '(solid fraction 0.12) and lightest at the mid-plane (0.06), with a 0.2 mm PZT-5A sensing skin bonded on top.')
frame = next(r for r in a['regions'] if r['id'] == 'frame')
core = next(r for r in a['regions'] if r['id'] == 'core')
sensor = next(r for r in a['regions'] if r['id'] == 'sensor')
def skin(rid, name):
    r = copy.deepcopy(frame)
    r.update({'id': rid, 'name': name, 'object': 'ex-fam-frame', 'extent': 'layer', 'process': 'proc-sheet'})
    return r
core.update({'object': 'ex-fam-frame', 'extent': 'layer', 'name': 'Graded lattice core'})
for k in core['composition']['constituents']:
    k['fraction'] = 0.09 if k['id'] == 'solid' else 0.91
core.pop('microstructure', None)
sensor.update({'object': 'ex-fam-frame', 'extent': 'layer', 'name': 'Sensing skin', 'process': 'proc-bond-sensor'})
sensor.pop('subvolume', None)
a['regions'] = [skin('skin-lower', 'Lower skin'), core, skin('skin-upper', 'Upper skin'), sensor]
a['objects'] = ['ex-fam-frame']
braze = lambda iid, name, regions: {
    'id': iid, 'name': name, 'regions': regions, 'preparation': 'vacuum brazed',
    'models': [{'kind': 'perfect-bonding', 'parameters': {'normalStrength': ill(8e6, 'Pa', 'a brazed joint between a skin and a lattice'),
                                                          'shearStrength': ill(6e6, 'Pa', 'a brazed joint between a skin and a lattice')}},
               {'kind': 'thermal-contact-resistance', 'parameters': {'resistance': ill(1e-4, 'm^2 K/W', 'a brazed joint')}}]}
a['interfaces'] = [
    braze('i-lower-core', 'Lower skin to lattice (brazed)', ['skin-lower', 'core']),
    braze('i-core-upper', 'Lattice to upper skin (brazed)', ['core', 'skin-upper']),
    {'id': 'i-upper-sensor', 'name': 'Upper skin to sensor (epoxy bond line)', 'regions': ['skin-upper', 'sensor'], 'preparation': 'bonded with epoxy',
     'models': [{'kind': 'finite-stiffness', 'parameters': {'normalStiffness': ill(1e13, 'Pa/m', 'a 0.1 mm epoxy bond line'),
                                                            'shearStiffness': ill(4e12, 'Pa/m', 'a 0.1 mm epoxy bond line'),
                                                            'normalStrength': ill(25e6, 'Pa', 'an epoxy bond'),
                                                            'shearStrength': ill(15e6, 'Pa', 'an epoxy bond')}},
                {'kind': 'perfect', 'parameters': {}}]}]
a['functions'] = [{'id': 'f-carry', 'name': 'Carry the load', 'kind': 'load-bearing', 'regions': ['skin-lower', 'core', 'skin-upper']},
                  {'id': 'f-sense', 'name': 'Sense strain', 'kind': 'sensing', 'regions': ['sensor']}]
a['processes'] = [
    {'id': 'proc-pbf-al', 'name': 'Laser powder-bed fusion (aluminium)', 'kind': 'powder-bed-fusion', 'parameters': {'buildDirection': [0, 0, 1]},
     'constraints': {'minLayerThickness': 3e-5, 'minFeatureSize': 3e-4, 'minStrutDiameter': 4e-4, 'dimensionalTolerance': 5e-5, 'maxDimension': 0.25,
                     'materialClasses': ['metal'], 'featureKinds': ['lattice'], 'minSelfSupportingAngle': 0.7853981633974483,
                     'maxBridgeLength': 0.005, 'emptiesEnclosedVoids': True,
                     'source': 'illustrative process limits for the example; not a machine\'s specification'}, 'note': ''},
    {'id': 'proc-sheet', 'name': 'Rolled sheet, machined to size', 'kind': 'machining', 'parameters': {},
     'constraints': {'minWallThickness': 5e-4, 'maxDimension': 1.0, 'source': 'illustrative limits for machining rolled aluminium sheet'}, 'note': ''},
    {'id': 'proc-bond-sensor', 'name': 'Bonding the sensing skin', 'kind': 'lamination', 'parameters': {},
     'constraints': {'minLayerThickness': 1e-4, 'maxLayerThickness': 1e-3, 'materialClasses': ['piezoelectric'], 'substrateClasses': ['metal'],
                     'source': 'illustrative limits of an adhesive bonding step'}, 'note': ''}]
a['features'] = [{
    'id': 'core-lattice', 'kind': 'lattice', 'region': 'core', 'materialId': 'mat-fam-al6061', 'shape': 'strut-network', 'family': 'cubic',
    'dimensions': {'cellSize': m(2.5e-3), 'strutDiameter': m(4.22e-4)}, 'distribution': 'graded',
    'note': 'the struts thicken from 0.42 mm at the mid-plane (solid fraction 0.06) to 0.61 mm at the skins (0.12), as the field '
            'fld-core-solid states; the dimension given is the thinnest strut, the one the printer must make'}]
a['stacks'] = [{
    'id': 'st-panel', 'name': 'Panel through its thickness', 'object': 'ex-fam-frame', 'axis': '+z', 'length': 0.2, 'width': 0.1,
    'layers': [{'id': 'skin-lower.0', 'region': 'skin-lower', 'thickness': 0.001, 'angle': 0.0},
               {'id': 'core.0', 'region': 'core', 'thickness': 0.010, 'angle': 0.0},
               {'id': 'skin-upper.0', 'region': 'skin-upper', 'thickness': 0.001, 'angle': 0.0},
               {'id': 'sensor.0', 'region': 'sensor', 'thickness': 0.0002, 'angle': 0.0}]}]
a['fields'] = [{'id': 'fld-core-solid', 'region': 'core', 'property': 'fraction:solid', 'axis': 'stack', 'kind': 'power-law',
                'measure': 'distance', 'from': 0.12, 'to': 0.06, 'exponent': 1.0, 'unit': '', 'realizable': True,
                'process': 'proc-pbf-al', 'provenance': 'assumed',
                'note': 'a graded strut diameter: the lattice is densest at the skins, where the bending stress is highest; '
                        'its mean solid fraction is 0.09, as in the uniform core'}]
# The witness coupon (REQ-CHAT-20261128-112): the lower skin brazed to a block of the core, printed and brazed
# with the panel, the specimen of the laboratory study. One joint, so a test through it determines that joint's
# contact resistance (through the whole panel the two joints are in series and only their sum is determined).
a['stacks'].append({
    'id': 'st-coupon', 'name': 'Witness coupon: lower skin brazed to a block of the core', 'object': 'ex-fam-frame', 'axis': '+z',
    'length': 0.025, 'width': 0.025,
    'layers': [{'id': 'coupon-skin.0', 'region': 'skin-lower', 'thickness': 0.001, 'angle': 0.0},
               {'id': 'coupon-core.0', 'region': 'core', 'thickness': 0.010, 'angle': 0.0}]})
# The structural sandwich (REQ-CHAT-20261128-112): the two skins and the graded core, joined by the brazes, the stack
# the optimization sizes. Lamination theory represents the brazes (perfect bonding) but not the sensing skin's
# epoxy bond line (finite stiffness), so the sensor and its bond line are not part of the sized stack.
a['stacks'].append({
    'id': 'st-sandwich', 'name': 'Structural sandwich: the skins and the graded core', 'object': 'ex-fam-frame', 'axis': '+z',
    'length': 0.2, 'width': 0.1,
    'layers': [{'id': 'sandwich-skin-lower.0', 'region': 'skin-lower', 'thickness': 0.001, 'angle': 0.0},
               {'id': 'sandwich-core.0', 'region': 'core', 'thickness': 0.010, 'angle': 0.0},
               {'id': 'sandwich-skin-upper.0', 'region': 'skin-upper', 'thickness': 0.001, 'angle': 0.0}]})
JOINT = 'interface.i-lower-core.thermal-contact-resistance.resistance'
COUPON = {'architecture': 'ap-graded', 'stack': 'st-coupon', 'analysis': 'thermal', 'metric': 'temperatureDrop', 'axisOption': 'heatFlux'}
TRUTH = 1.7e-4  # the synthetic runs' contact resistance; the record states 1e-4
RUNS = {'k-joint-run1.csv': ('calibration', [5e3, 1e4, 1.5e4, 2e4, 2.5e4], [0.04, -0.06, 0.03, -0.02, 0.05]),
        'k-joint-run2.csv': ('validation', [7.5e3, 1.25e4, 1.75e4, 2.25e4], [-0.03, 0.05, -0.04, 0.02])}
d['extensions']['laboratory'] = {
    'format': 'resonant.laboratory', 'version': 1, 'imports': [], 'comparisons': [], 'calibrations': [], 'validations': [], 'sources': [],
    'studies': [{
        'id': 'st-joint', 'name': "The brazed joint's contact resistance from the witness coupon",
        'objective': "Calibrate the lower brazed joint's thermal contact resistance against the coupon's temperature drop",
        'hypothesis': 'The handbook-style record (1e-4 m^2 K/W) underestimates the joint as brazed',
        'domain': 'thermal', 'specimen': 'the witness coupon: the lower skin brazed to a 10 mm block of the graded core, 25 mm square',
        'operator': '', 'status': 'planned',
        'models': [{'kind': 'matter-architecture', 'id': 'ap-graded', 'revision': '', 'label': 'AP-1', 'note': 'the stack st-coupon'}],
        'deviations': [],
        'conditions': {'model': {'id': 'matter.stack-metric', 'configuration': COUPON},
                       'files': [{'path': 'data/' + f, 'role': role} for f, (role, _, _) in RUNS.items()]},
        'datasets': [], 'notes': ['the runs are synthetic: generated from the model with a contact resistance of 1.7e-4 m^2 K/W, '
                                  'with fixed offsets of a few hundredths of a kelvin; not a physical measurement']}]}
# The optimization (REQ-CHAT-20261128-112): mass against bending stiffness of the structural sandwich over the skins
# and the grading of the core, the struts kept printable. Lamination theory, so each candidate takes milliseconds.
d['extensions']['optimization'] = {'version': 1, 'problems': [{
    'format': 'resonant.optimization.problem', 'version': 1, 'id': 'ap-tradeoff', 'name': 'AP-1: mass against bending stiffness',
    'description': ('The two skin thicknesses and the grading exponent of the core of the structural sandwich (st-sandwich: the sensing '
                    'skin and its bond line are left out, lamination theory does not represent the bond line): thicker skins and a core '
                    'densest at the skins carry bending better and weigh more. Two objectives, so the answer is a set of designs that '
                    'trade one for the other (a Pareto set), not one score; every candidate must stay printable.'),
    'template': '', 'adapter': 'matter', 'model': 'matter.analyses', 'validationModel': '',
    'adapterConfig': {'architecture': 'ap-graded', 'stack': 'st-sandwich', 'manufacturing': 'constrain',
                      'analyses': [{'analysis': 'laminate', 'options': {}}],
                      'variables': ['matter/layer/st-sandwich/0/thickness', 'matter/layer/st-sandwich/2/thickness', 'matter/field/fld-core-solid/exponent']},
    'designSpace': {'derived': [], 'variables': [
        {'active': True, 'binding': 'matter/layer/st-sandwich/0/thickness', 'group': 'st-sandwich', 'id': 'skin-lower.thickness', 'initial': 0.001,
         'kind': 'continuous', 'label': 'Lower skin thickness', 'locked': False, 'lower': 0.0005, 'upper': 0.002, 'role': 'thickness', 'unit': 'm'},
        {'active': True, 'binding': 'matter/layer/st-sandwich/2/thickness', 'group': 'st-sandwich', 'id': 'skin-upper.thickness', 'initial': 0.001,
         'kind': 'continuous', 'label': 'Upper skin thickness', 'locked': False, 'lower': 0.0005, 'upper': 0.002, 'role': 'thickness', 'unit': 'm'},
        {'active': True, 'binding': 'matter/field/fld-core-solid/exponent', 'group': 'fields', 'id': 'core.grading', 'initial': 1.0,
         'kind': 'continuous', 'label': 'Grading exponent of the core', 'locked': False, 'lower': 0.3, 'upper': 3.0, 'role': 'parameter', 'unit': ''}]},
    'objectives': [
        {'id': 'mass', 'label': 'Mass per area', 'quantity': 'laminate.massPerArea', 'scale': 1.0, 'sense': 'minimize', 'target': 0.0, 'unit': 'kg/m^2', 'weight': 1.0},
        {'id': 'stiffness', 'label': 'Bending stiffness', 'quantity': 'laminate.bendingStiffness', 'scale': 1.0, 'sense': 'maximize', 'target': 0.0, 'unit': 'N m', 'weight': 1.0}],
    'constraints': [{'category': 'manufacturing', 'hard': True, 'id': 'make', 'label': 'Printable', 'limit': 0.0, 'penalty': 1.0,
                     'quantity': 'manufacturing.violations', 'relation': '<=', 'scale': 1.0, 'tolerance': 0.0, 'unit': ''}],
    'algorithm': {'algorithm': 'nsga2', 'checkpointEvery': 0, 'gradientStep': 0.0001, 'initialStep': 0.15, 'maxEvaluations': 160, 'maxSeconds': 0.0,
                  'memoryBudgetBytes': 0.0, 'parallel': 0, 'pointsPerVariable': 5, 'populationSize': 16, 'samples': 32, 'seed': 3, 'tolerance': 1e-06}}]}
out = sys.argv[1]
json.dump(d, open(out, 'w'), indent=1)

import resonant
from resonant_api import connect
from google.protobuf import json_format
p = resonant.project.open(out)
c = connect(project=p)
def derive(new_id, name, change):
    doc = json.loads(json.dumps(a))
    change(doc)
    doc['id'] = new_id
    doc['name'] = name
    r = c.MatterService.DeriveArchitectureRevision(architecture_id='ap-graded', architecture=doc, new_id=new_id, name=name, reason='alternative')
    return r
def uniform(doc):
    doc['fields'] = []
    doc['features'][0]['dimensions'] = {'cellSize': m(2.5e-3), 'strutDiameter': m(5.21e-4)}
    doc['features'][0]['distribution'] = 'periodic'
    doc['features'][0]['note'] = 'uniform struts of 0.52 mm: solid fraction 0.09 everywhere, the graded core\'s mean'
    for r in doc['regions']:
        if r['id'] == 'core':
            for k in r['composition']['constituents']:
                k['fraction'] = 0.09 if k['id'] == 'solid' else 0.91
    doc['description'] = 'The same panel with a uniform lattice core of the same mass: solid fraction 0.09 through the thickness.'
def fine(doc):
    doc['features'][0]['dimensions'] = {'cellSize': m(1e-3), 'strutDiameter': m(1.69e-4)}
    doc['features'][0]['note'] = 'the same grading in 1 mm cells: struts from 0.17 mm at the mid-plane to 0.24 mm at the skins'
    doc['description'] = ('The graded panel in a lattice of 1 mm cells: ten cells across the core, so the continuum model of the '
                          'core holds, but struts from 0.17 to 0.24 mm, thinner than the 0.4 mm the printer makes.')
derive('ap-uniform', 'AP-1 alternative: uniform lattice core', uniform)
derive('ap-fine', 'AP-1 alternative: fine lattice (1 mm cells)', fine)
import os
truth = json.loads(json.dumps(a))
truth['id'] = 'ap-synthetic-truth'
for i in truth['interfaces']:
    if i['id'] == 'i-lower-core':
        for model in i['models']:
            if model['kind'] == 'thermal-contact-resistance':
                model['parameters']['resistance']['value'] = TRUTH
c.MatterService.SetArchitecture(architecture=truth)
data = os.path.join(os.path.dirname(os.path.abspath(out)), 'data')
os.makedirs(data, exist_ok=True)
for name, (role, fluxes, offsets) in RUNS.items():
    rows = []
    for q, e in zip(fluxes, offsets):
        r = json_format.MessageToDict(c.MatterService.AnalyzeStack(architecture_id='ap-synthetic-truth', stack_id='st-coupon', analysis='thermal',
                                                                   options={'heatFlux': q}).result)
        rows.append((q, r['metrics']['temperatureDrop'] + e))
    with open(os.path.join(data, name), 'w') as f:
        f.write('# provenance: synthetic\n'
                '# note: generated with the Resonant stack model (through-thickness conduction of the witness coupon st-coupon of AP-1) '
                'with a contact resistance of 1.7e-4 m^2 K/W at the lower brazed joint and fixed offsets of a few hundredths of a kelvin '
                '- not a physical measurement\n'
                '# instrument: synthetic heat-flux meter and thermocouples across the coupon (example)\n'
                '# role: ' + role + '\n'
                'heat flux [W/m^2], temperature [K], temperature uncertainty [K]\n')
        for q, dt in rows:
            f.write(f'{q:g}, {dt:.4f}, 0.05\n')
c.MatterService.DeleteArchitecture(architecture_id='ap-synthetic-truth')
resonant.project.save(p, out)
print('written', out)
