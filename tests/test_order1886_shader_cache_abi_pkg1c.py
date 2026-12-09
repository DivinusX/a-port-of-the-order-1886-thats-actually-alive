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

    def test_only_the_shader_binary_version_moves_to_18(self):
        source = (ROOT / 'gpu' / 'shadps4' / 'video_core' / 'renderer_vulkan' /
                  'vk_pipeline_serialization.cpp').read_text(encoding='utf-8')
        # Pkg-1C-V1: refuses version-17 metas and the SPIR-V they name, on every path.
        self.assertIn('ShaderBinaryVersion = 18u;', source)
        # Unrelated formats stay: no SPIR-V in pipeline keys, no new meta layout.
        self.assertIn('ShaderMetaVersion = 11u;', source)
        self.assertIn('PipelineKeyVersion = 8u;', source)
        # The header is classified (short metas included) before any other read.
        body = source[source.index('bool LoadShaderMeta('):]
        body = body[:body.index('meta.Read(perm_hash_ar)')]
        self.assertIn('ReplayPolicy::MetaHeaderSize', body)
        self.assertIn('ReplayPolicy::ClassifyMetaHeader(', body)
        self.assertIn('CurrentShaderBinaryVersion()', body)

    def test_the_launcher_keeps_driver_pipeline_binaries_off(self):
        source = (ROOT / 'order1886.py').read_text(encoding='utf-8')
        self.assertIn("'ORDER1886_PIPELINE_BINARIES': '0',", source)

    def test_the_launcher_points_the_runtime_at_its_build_cache(self):
        with tempfile.TemporaryDirectory() as folder:
            runtime = Path(folder) / 'order1886-runtime'
            runtime.write_bytes(b'runtime')
            (Path(folder) / 'gpu').mkdir()
            (Path(folder) / 'gpu' / 'libps4gpu.so').write_bytes(b'pkg-1c-v1 emitter')
            user = Path(folder) / 'user'
            user.mkdir()
            env = order1886.runtime_environment(runtime, user)
            self.assertEqual(Path(env['ORDER1886_GPU_USER_DIR']),
                             user / 'gpu' / order1886._shader_cache_abi(runtime))

if __name__ == '__main__':
    unittest.main()
