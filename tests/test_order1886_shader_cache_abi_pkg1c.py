"""Pkg-1C: a build whose GPU library emits different SPIR-V never replays another build's cache.

G3-F01 changes the SPIR-V of vertex shaders without changing ShaderBinaryVersion (17). The launcher
keeps that safe because each build's persistent shader data lives under its own ABI directory
(order1886._shader_cache_abi) and seeds are refused unless built for that exact ABI.
"""
from pathlib import Path
import json
import os
import tempfile
import unittest

import order1886

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipIf(os.name == 'nt', 'the Linux ABI covers the separate GPU library')
class ShaderCacheAbiTests(unittest.TestCase):
    def _build(self, folder, gpu_bytes):
        runtime = Path(folder) / 'order1886-runtime'
        runtime.write_bytes(b'runtime')
        (Path(folder) / 'gpu').mkdir(exist_ok=True)
        (Path(folder) / 'gpu' / 'libps4gpu.so').write_bytes(gpu_bytes)
        return order1886._shader_cache_abi(runtime)

    def test_a_different_gpu_library_gets_its_own_cache_directory(self):
        with tempfile.TemporaryDirectory() as old, tempfile.TemporaryDirectory() as new:
            baseline = self._build(old, b'v0.2.74 emitter')
            candidate = self._build(new, b'pkg-1c emitter')
            self.assertNotEqual(baseline, candidate)
            self.assertTrue(baseline.startswith(order1886.SHADER_CACHE_ABI + '-'))
            self.assertTrue(candidate.startswith(order1886.SHADER_CACHE_ABI + '-'))

    def test_the_same_binaries_reuse_their_directory(self):
        with tempfile.TemporaryDirectory() as one, tempfile.TemporaryDirectory() as two:
            self.assertEqual(self._build(one, b'same'), self._build(two, b'same'))

    def test_a_seed_built_for_another_abi_is_refused(self):
        import order1886_cache as cache
        with tempfile.TemporaryDirectory() as state, tempfile.TemporaryDirectory() as install:
            bundle = Path(install) / 'shader-cache' / 'CUSA00076'
            bundle.mkdir(parents=True)
            (bundle / 'bundle.json').write_text(json.dumps(
                {'shader_cache_abi': order1886.SHADER_CACHE_ABI + '-' + '0' * 24, 'files': {}}),
                encoding='utf-8')
            receipts = cache.import_shader_cache_seeds(state, install, log=lambda *_: None,
                                                       abi=order1886.SHADER_CACHE_ABI + '-' + '1' * 24)
            self.assertTrue(receipts and all('skipped' in receipt for receipt in receipts), receipts)

    def test_the_cached_spirv_is_versioned_but_the_version_is_unchanged_here(self):
        source = (ROOT / 'gpu' / 'shadps4' / 'video_core' / 'renderer_vulkan' /
                  'vk_pipeline_serialization.cpp').read_text(encoding='utf-8')
        # The .meta check that would refuse an older module: present.
        self.assertIn('if (binary_version != CurrentShaderBinaryVersion())', source)


if __name__ == '__main__':
    unittest.main()
