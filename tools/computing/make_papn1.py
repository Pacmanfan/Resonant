#!/usr/bin/env python3
"""Writes PAPN-1, the Programmable Acoustic Physical Processing Network (REQ-CHAT-20261128-171).

    PYTHONPATH=python RESONANT_PYTHON_MODULE_DIR=build/debug/src/python \
        python3 tools/computing/make_papn1.py examples/computing/papn-1.resonant

PAPN-1 is a small network that can be analysed by hand: two open Helmholtz resonators driven by
loudspeakers (the inputs), three closed cavities read by microphones (the outputs), two necks and two
rigid pistons. Each piston's suspension is two strips of a shunted piezoelectric layer: the circuit
across each strip's electrodes (open, short) sets the strip's stiffness, so the material state of the
strips programs the band each piston passes into the combining cavity c2. The material is the one of
Demonstration T (examples/computing/programmable-cavities.resonant): PZT-5A handbook values with an
illustrative spread.

Configurations: every strip open; every strip short; piston 1 open and piston 2 short ("split"); and
every strip open with the mouths' baffles removed (a boundary condition: the mouths radiate unflanged).

Operations: a band-pass from input 1 into c2; the cancellation of input 2 against input 1 in c2; the
frequency-response features of the three cavities. Their operating points are taken from the model,
never typed in: the filter's centre is the open state's band (to the nearest hertz, so that the test
tones share a whole-period window) with its computed -3 dB width, and the cancellation's frequency is
where the split state's two paths into c2 come closest to opposite (|1 + H2/H1| smallest). The study
(the request kind 'study', 'papn-1') then runs every operation on every configuration.

The scene draws every cavity, neck, piston and strip where the full-wave model lays the network out
(REQ-CHAT-20261130-008): the layout is the application's own, returned by a full-wave request of a
single time step, and each node and coupling names its object (physicalRef). The scene is for
orientation; no model reads it.

Dimensions and the piston's damping are illustrative and labelled so; no PAPN-1 has been built or
measured (docs/computing/PAPN_1.md, docs/computing/PAPN_1_FULL_WAVE.md).
"""
import copy
import json
import math
import sys

sys.path.insert(0, 'python')

SOURCE = 'examples/computing/programmable-cavities.resonant'  # the shunted PZT-5A layer of Demonstration T
out = sys.argv[1] if len(sys.argv) > 1 else 'examples/computing/papn-1.resonant'

doc = copy.deepcopy(json.load(open(SOURCE)))
doc['project']['name'] = 'PAPN-1 programmable acoustic processing network'
fpcm = doc['extensions']['fpcm']
region = fpcm['regions'][0]
fpcm['regions'] = []
for i in (1, 2):
    r = copy.deepcopy(region)
    r['id'] = f'suspension-{i}'
    r['name'] = f"Piston {i}'s suspension: two strips of the shunted layer"
    fpcm['regions'].append(r)
demo_t = doc['extensions']['physical-computing']['designs'][0]
revision = demo_t['devices'][0]['programmableElements'][0]['materialRevision']
bench_boundary = copy.deepcopy(demo_t['benchmarks'][0]['boundary'])


def resonator(cavity_radius, cavity_length, neck_radius, neck_length):
    return {'cavityRadius': cavity_radius, 'cavityLength': cavity_length, 'neckRadius': neck_radius, 'neckLength': neck_length,
            'flanged': True, 'opening': 'outside'}


DAMPING = 0.5  # N s/m, the suspension's loss: illustrative (a lightly damped flexure)
device = {
    'id': 'papn', 'name': 'PAPN-1', 'backend': 'acoustic.helmholtz-network',
    'description': ('two open Helmholtz resonators driven by loudspeakers, three closed cavities read by microphones, two necks and two '
                    'rigid pistons whose suspensions are shunted piezoelectric strips'),
    'modelFidelity': '',
    'network': {
        'nodes': [
            {'id': 'r1', 'kind': 'helmholtz-resonator', 'name': 'Input resonator 1 (open mouth)', 'physicalRef': '', 'domain': '',
             'parameters': resonator(0.02, 0.03, 0.012, 0.005)},
            {'id': 'r2', 'kind': 'helmholtz-resonator', 'name': 'Input resonator 2 (open mouth)', 'physicalRef': '', 'domain': '',
             'parameters': resonator(0.02, 0.03, 0.012, 0.005)},
            {'id': 'c1', 'kind': 'acoustic-cavity', 'name': 'Output cavity 1', 'physicalRef': '', 'domain': '', 'parameters': {'volume': 1.5e-4}},
            {'id': 'c2', 'kind': 'acoustic-cavity', 'name': 'Output cavity 2, where the pistons combine', 'physicalRef': '', 'domain': '',
             'parameters': {'volume': 1.0e-4}},
            {'id': 'c3', 'kind': 'acoustic-cavity', 'name': 'Output cavity 3', 'physicalRef': '', 'domain': '', 'parameters': {'volume': 0.8e-4}}],
        'couplings': [
            {'id': 'n1', 'kind': 'acoustic-neck', 'from': 'r1', 'to': 'c1', 'name': 'Neck r1-c1', 'physicalRef': '',
             'parameters': {'radius': 0.004, 'length': 0.03}},
            {'id': 'p1', 'kind': 'acoustic-piston', 'from': 'r1', 'to': 'c2', 'name': 'Programmable piston 1', 'physicalRef': '',
             'parameters': {'mass': 0.1, 'radius': 0.01, 'damping': DAMPING}},
            {'id': 'p2', 'kind': 'acoustic-piston', 'from': 'r2', 'to': 'c2', 'name': 'Programmable piston 2', 'physicalRef': '',
             'parameters': {'mass': 0.1, 'radius': 0.01, 'damping': DAMPING}},
            {'id': 'n3', 'kind': 'acoustic-neck', 'from': 'r2', 'to': 'c3', 'name': 'Neck r2-c3', 'physicalRef': '',
             'parameters': {'radius': 0.004, 'length': 0.025}}],
        'inputs': [{'id': f'm{i}', 'node': f'r{i}', 'name': f'Loudspeaker at mouth {i}', 'quantity': 'pressure',
                    'limits': {'lowFrequency': 50.0, 'highFrequency': 1000.0, 'maximumAmplitude': 5.0}} for i in (1, 2)],
        # c2's microphone is listed first: it is the network's primary output, the one an operation reads unless it names another.
        'outputs': [{'id': f'q{i}', 'node': f'c{i}', 'name': f'Microphone in cavity {i}', 'quantity': 'pressure', 'limits': {}} for i in (2, 1, 3)]},
    'programmableElements': [
        {'id': f'p{i}-strips', 'name': f"Piston {i}'s suspension strips", 'region': f'suspension-{i}', 'materialRevision': revision,
         'target': f'p{i}', 'parameter': 'stiffness', 'geometry': 'axial-strip', 'geometryParameters': {}, 'cells': []} for i in (1, 2)],
    'encodings': [{'channels': ['m1'], 'kind': 'amplitude', 'limits': {}, 'note': ''},
                  {'channels': ['m2'], 'kind': 'amplitude', 'limits': {}, 'note': ''}],
    'limitations': ['lumped acoustic model: the cavities, the necks and the pistons small against the wavelength',
                    'the pistons are rigid and their suspensions quasi-static strips; in the full-wave model each piston is a disk of '
                    'rigid cells on a lumped suspension (ADR-000332)',
                    'the loudspeakers and microphones are models'],
    'parentKey': '', 'revision': 1,
    'provenance': {'origin': 'authored', 'author': 'resonant', 'tool': 'tools/computing/make_papn1.py', 'created': '2026-12-05T00:00:00Z',
                   'derivedFrom': [], 'note': 'illustrative dimensions and damping'}}


def state(region_id, kind):
    return {'region': region_id, 'cells': [], 'materialRevision': revision, 'controls': {}, 'snapshot': '',
            'shunt': {'kind': kind, 'capacitance': 0.0, 'resistance': 0.0}}


def configuration(cid, name, states, description, **extra):
    c = {'id': cid, 'name': name, 'device': 'papn', 'description': description, 'materialStates': states, 'activeInputs': [], 'activeOutputs': [],
         'couplingParameters': {}, 'nodeParameters': {}, 'disabledCouplings': [], 'parentKey': '', 'revision': 1,
         'provenance': {'origin': 'authored', 'author': '', 'tool': '', 'created': '', 'derivedFrom': [], 'note': ''}}
    c.update(extra)
    return c


configurations = [
    configuration('open', 'Every strip open-circuited', [state('suspension-1', 'open'), state('suspension-2', 'open')],
                  'both suspensions at their stiffest: both pistons pass the same band'),
    configuration('short', 'Every strip short-circuited', [state('suspension-1', 'short'), state('suspension-2', 'short')],
                  'both suspensions at their softest: both bands move down'),
    configuration('split', 'Piston 1 open, piston 2 short', [state('suspension-1', 'open'), state('suspension-2', 'short')],
                  'the two pistons pass different bands; between them their paths into c2 are nearly opposite in phase'),
    configuration('baffle-off', "Every strip open, the mouths' baffles removed", [state('suspension-1', 'open'), state('suspension-2', 'open')],
                  'a boundary condition: the mouths radiate unflanged instead of into a half space',
                  nodeParameters={'r1': {'flanged': False}, 'r2': {'flanged': False}}),
]


def build_design(centre, bandwidth, cancel_hz, note):
    return {
        'format': 'resonant.physical-computing', 'version': 1, 'id': 'papn-1', 'name': 'PAPN-1: programmable acoustic processing network',
        'revision': 1, 'parentKey': '',
        'description': ('Two open resonators (the inputs), three closed cavities (the outputs), two necks and two pistons whose suspensions '
                        'are shunted piezoelectric strips: the strips\' material state programs the band each piston passes, and so which '
                        'operation the network performs. REQ-CHAT-20261128-171.'),
        'devices': [device], 'configurations': configurations,
        'task': {'id': 'papn-task', 'name': 'PAPN-1 operations', 'description': '', 'sequences': [],
                 'operations': [
                     {'id': 'filter', 'name': 'Band selection from input 1 into cavity 2', 'kind': 'frequency-selective-filter',
                      'inputs': ['x'], 'outputs': ['y'],
                      'parameters': {'filterType': 'band-pass', 'centerFrequency': centre, 'bandwidth': bandwidth},
                      'precision': {'metric': 'relative-rms', 'tolerance': 0.2}, 'references': ['analytical', 'digital', 'simulated']},
                     {'id': 'cancel', 'name': 'Cancel input 2 against input 1 in cavity 2', 'kind': 'cancellation',
                      'inputs': ['a', 'b'], 'outputs': ['s'], 'parameters': {'frequency': cancel_hz},
                      'precision': {'metric': 'absolute-error', 'tolerance': 0.1}, 'references': ['analytical', 'simulated']},
                     {'id': 'features', 'name': 'Frequency-response features of the three cavities', 'kind': 'feature-extraction',
                      'inputs': ['x'], 'outputs': ['y'], 'parameters': {}, 'references': ['digital', 'simulated']}],
                 'representations': [
                     {'id': 'x', 'kind': 'signal', 'length': 4096, 'minimum': -1.0, 'maximum': 1.0, 'unit': '1', 'name': '', 'alphabet': 0, 'resolution': 0.0},
                     {'id': 'y', 'kind': 'signal', 'length': 4096, 'unit': '1', 'name': '', 'alphabet': 0, 'resolution': 0.0},
                     {'id': 'a', 'kind': 'real-scalar', 'length': 1, 'minimum': -1.0, 'maximum': 1.0, 'resolution': 0.01, 'unit': '1', 'name': '', 'alphabet': 0},
                     {'id': 'b', 'kind': 'real-scalar', 'length': 1, 'minimum': -1.0, 'maximum': 1.0, 'resolution': 0.01, 'unit': '1', 'name': '', 'alphabet': 0},
                     {'id': 's', 'kind': 'real-scalar', 'length': 1, 'unit': '1', 'name': '', 'alphabet': 0, 'resolution': 0.0}]},
        'encodings': [
            {'id': 'ea', 'name': 'The value a as loudspeaker 1\'s amplitude', 'kind': 'amplitude', 'representation': 'a', 'device': 'papn',
             'channels': ['m1'], 'parameters': {'referenceAmplitude': 1.0, 'signed': True, 'carrierFrequency': cancel_hz}},
            {'id': 'eb', 'name': 'The value b as loudspeaker 2\'s amplitude', 'kind': 'amplitude', 'representation': 'b', 'device': 'papn',
             'channels': ['m2'], 'parameters': {'referenceAmplitude': 1.0, 'signed': True, 'carrierFrequency': cancel_hz}}],
        'excitations': [
            {'id': 'identification', 'name': 'Identification noise at both mouths', 'kind': 'noise', 'device': 'papn', 'channels': ['m1', 'm2'],
             'phaseReference': '',
             'parameters': {'lowFrequency': {'value': 100.0, 'unit': 'Hz'}, 'highFrequency': {'value': 800.0, 'unit': 'Hz'},
                            'rms': {'value': 1.0, 'unit': 'Pa'}, 'seed': 5}}],
        'readouts': [
            {'id': 'mics', 'name': 'Cavity microphones (models)', 'device': 'papn', 'decoding': 'amplitude', 'decodingParameters': {}, 'calibration': '',
             'sampling': {'rate': 16000.0, 'duration': 0.2},
             'sensors': [{'id': f'mic{i}', 'channel': f'q{i}', 'kind': 'linear', 'name': '',
                          'parameters': {'noiseRms': 0.002, 'bandwidth': 5000.0, 'bits': 16, 'range': 20.0}} for i in (2, 1, 3)]}],
        'uncertaintyModels': [
            {'id': 'tolerances', 'name': 'Manufacturing tolerances and the strips\' stiffness', 'method': 'monte-carlo', 'samples': 60, 'seed': 9,
             'parameters': [{'path': f'coupling:p{i}.mass', 'distribution': 'normal', 'spread': 0.02, 'relative': True} for i in (1, 2)] +
                           [{'path': f'coupling:p{i}.radius', 'distribution': 'normal', 'spread': 0.01, 'relative': True} for i in (1, 2)] +
                           [{'path': f'coupling:p{i}.stiffness', 'distribution': 'normal', 'spread': 0.03, 'relative': True} for i in (1, 2)]}],
        'benchmarks': [
            {'id': 'papn-bench', 'name': 'The three operations in every configuration', 'operations': ['filter', 'cancel', 'features'],
             'configurations': [c['id'] for c in configurations], 'metrics': ['relative-rms', 'absolute-error', 'repeatability', 'snr', 'latency', 'energy'],
             'repeats': 60, 'seed': 4, 'conditions': {'temperature': '20 degC (air density and sound speed of the medium)'},
             'boundary': bench_boundary}],
        'calibrations': [], 'references': [], 'validations': [], 'noiseModels': [],
        'provenance': {'origin': 'authored', 'author': 'resonant', 'tool': 'tools/computing/make_papn1.py', 'created': '2026-12-05T00:00:00Z',
                       'derivedFrom': [], 'note': note}}


def scene_objects(layout):
    """The scene's objects where the full-wave layout puts each element, and the object of each node and coupling."""
    objects, refs = [], {}

    def obj(oid, name, kind, parameters, position, rotation=(0.0, 0.0, 0.0)):
        objects.append({'id': oid, 'type': 'geometry', 'name': name, 'visible': True,
                        'transform': {'position': [float(v) for v in position], 'rotation': [float(v) for v in rotation], 'scale': [1, 1, 1]},
                        'children': [], 'geometry': {'kind': kind, 'parameters': parameters}})

    names = {n['id']: n['name'] for n in device['network']['nodes']}
    names.update({k['id']: k['name'] for k in device['network']['couplings']})
    cavities = {c['node']: c for c in layout['cavities']}
    for c in layout['cavities']:
        x, y = c['axis']
        oid = f"papn-{c['node']}"
        obj(oid, names[c['node']], 'cylinder', {'radius': c['radius'], 'height': c['zTop'] - c['zBottom']}, (x, y, 0.5 * (c['zTop'] + c['zBottom'])))
        refs[c['node']] = oid
        if c['open']:  # the mouth neck, from the cavity's top to the baffle's face (z = 0)
            obj(f"{oid}-mouth", f"Mouth of {c['node']}, where its loudspeaker drives", 'cylinder',
                {'radius': c['neckRadius'], 'height': c['neckLength']}, (x, y, -0.5 * c['neckLength']))
    for t in layout['necks']:
        sx, sy, sz = t['start']
        ex, ey, _ = t['end']
        length = math.hypot(ex - sx, ey - sy)
        ux, uy = (ex - sx) / length, (ey - sy) / length
        along_x = abs(ux) > 0.5
        rotation = (0.0, math.pi / 2, 0.0) if along_x else (math.pi / 2, 0.0, 0.0)  # a cylinder's axis is z
        ra, rb = cavities[t['from']]['radius'], cavities[t['to']]['radius']
        mid = (0.5 * (sx + ux * ra + ex - ux * rb), 0.5 * (sy + uy * ra + ey - uy * rb), sz)  # between the two side walls
        oid = f"papn-{t['coupling']}"
        if t['kind'] == 'piston':
            # The bore, the piston disk at its middle, and the two suspension strips beside the disk, along the bore.
            px, py, pz = t['pistonAt']
            obj(oid, names[t['coupling']], 'cylinder', {'radius': t['radius'], 'height': t['gap']}, mid, rotation)
            obj(f"{oid}-disk", f"The rigid disk of {t['coupling']}", 'cylinder', {'radius': t['radius'], 'height': 0.002}, (px, py, pz), rotation)
            off = t['radius'] + 0.002
            for s, side in ((1, 1.0), (2, -1.0)):
                obj(f"{oid}-strip-{s}", f"Suspension strip {s} of {t['coupling']}: shunted PZT-5A, 20 x 1 x 0.05 mm", 'box',
                    {'width': 0.02 if along_x else 0.001, 'depth': 0.001 if along_x else 0.02, 'height': 0.0005},
                    (px - uy * side * off, py + ux * side * off, pz))
        else:
            obj(oid, names[t['coupling']], 'cylinder', {'radius': t['radius'], 'height': t['gap']}, mid, rotation)
        refs[t['coupling']] = oid
    return objects, refs


def write(design):
    doc['extensions']['physical-computing']['designs'] = [design]
    json.dump(doc, open(out, 'w'), indent=1)


# A first design: the operating points are found from its model, then written into the final one.
write(build_design(300.0, 1.0, 290.0, 'sizing pass'))
import resonant  # noqa: E402
from resonant_api.client import connect  # noqa: E402
from google.protobuf.json_format import MessageToDict  # noqa: E402

project = resonant.project.open(out)
api = connect(project=project)
design = doc['extensions']['physical-computing']['designs'][0]


def request(spec):
    return MessageToDict(api.PhysicalComputingService.RunPhysicalComputing(spec=dict(spec, design=design)).result)['result']


def transfer(cfg, channel, frequencies):
    t = request({'kind': 'transfer', 'configuration': cfg, 'input': channel, 'output': 'q2', 'frequencies': frequencies})
    return [complex(a, b) for a, b in zip(t['real'], t['imaginary'])]


# The open state's band from input 1 into c2: its peak and -3 dB width on a fine grid around the program's largest response.
programmed = request({'kind': 'program', 'configuration': 'open'})
peak = next(r['frequencyHz'] for r in programmed['network']['largestResponses'] if r['input'] == 'm1' and r['output'] == 'q2')
grid = [peak - 5.0 + 0.005 * k for k in range(2001)]
h = [abs(z) for z in transfer('open', 'm1', grid)]
top = max(h)
inside = [f for f, v in zip(grid, h) if v >= top / 2 ** 0.5]
centre, bandwidth = float(round(peak)), round(max(inside) - min(inside), 2)
# The split state's cancellation: where |1 + H2/H1| into c2 is smallest, between the two pistons' bands.
grid = [250.0 + 0.1 * k for k in range(801)]
h1, h2 = transfer('split', 'm1', grid), transfer('split', 'm2', grid)
residual = [abs(1.0 + b / a) for a, b in zip(h1, h2)]
best = min(range(len(grid)), key=lambda k: residual[k])
cancel_hz = round(grid[best], 1)
note = ('illustrative dimensions and damping; the operating points are taken from the model: the filter is centred on the open state\'s '
        f'band ({peak:.2f} Hz, to the nearest hertz) with its computed -3 dB width ({bandwidth} Hz); the cancellation runs at {cancel_hz} Hz, '
        f'where the split state\'s two paths into c2 come closest to opposite (|1 + H2/H1| = {residual[best]:.3f}); '
        'material constants from the PZT-5A handbook values with an illustrative spread; nothing is built or measured')
write(build_design(centre, bandwidth, cancel_hz, note))
# The scene: the network where the full-wave model lays it out (one time step, on the CPU; the layout does not depend on the run).
design = doc['extensions']['physical-computing']['designs'][0]
layout = request({'kind': 'full-wave', 'configuration': 'open', 'drive': 'm1', 'cellSize': 0.002, 'duration': 2e-5, 'frames': 1,
                  'backend': 'cpu'})['layout']
objects, refs = scene_objects(layout)
doc['scene']['objects'] = objects
for n in device['network']['nodes']:
    n['physicalRef'] = refs[n['id']]
for k in device['network']['couplings']:
    k['physicalRef'] = refs[k['id']]
write(build_design(centre, bandwidth, cancel_hz, note))
print(f'written {out}: filter at {centre} Hz ({bandwidth} Hz wide), cancellation at {cancel_hz} Hz (|1 + H2/H1| = {residual[best]:.3f})')
