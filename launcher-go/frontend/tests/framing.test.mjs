import test from 'node:test';
import assert from 'node:assert/strict';
import {framingChip, framingLabel} from '../.test-build/framing.js';

const t = value => value;

test('a matching framing shows the effective label plainly', () => {
  assert.equal(framingChip({requested: 'original', effective: 'original', restart_required: false}, 'original', t),
               'Original cinematic aspect');
  assert.equal(framingChip({requested: '16:9', effective: '16:9', restart_required: false}, '16:9', t),
               '16:9 Vert+ (experimental)');
});

test('a pending switch names the requested value and the restart, never claims success', () => {
  assert.equal(framingChip({requested: '16:9', effective: 'original', restart_required: true}, '16:9', t),
               '16:9 Vert+ (experimental) — applies after restart');
  assert.equal(framingChip({requested: 'original', effective: '16:9', restart_required: true}, 'original', t),
               'Original cinematic aspect — applies after restart');
});

test('without a completed boot the requested value is shown unadorned', () => {
  assert.equal(framingChip({requested: '16:9', effective: null, restart_required: false}, '16:9', t),
               '16:9 Vert+ (experimental)');
  assert.equal(framingChip(undefined, 'original', t), 'Original cinematic aspect');
});

test('labels map both profiles', () => {
  assert.equal(framingLabel('16:9', t), '16:9 Vert+ (experimental)');
  assert.equal(framingLabel('original', t), 'Original cinematic aspect');
});
