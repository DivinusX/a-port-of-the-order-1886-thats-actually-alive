"""Pkg-1C (G3-F01/F02): the stage policy stays where the fix put it."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
VK = ROOT / 'gpu' / 'shadps4' / 'video_core' / 'renderer_vulkan'
RECOMPILER = ROOT / 'gpu' / 'shadps4' / 'shader_recompiler'


class SubgroupStagePolicyTests(unittest.TestCase):
    def test_graphics_stages_require_64_only_where_the_device_lists_them(self):
        source = (VK / 'vk_graphics_pipeline.cpp').read_text(encoding='utf-8')
        self.assertIn('instance.CanRequireSubgroupSize64(stage.stage) ? &subgroup_size_ci : nullptr',
                      source)
        self.assertNotIn('stage.pNext = instance.IsSubgroupSize64Supported()', source)

    def test_compute_keeps_its_request_unchanged(self):
        source = (VK / 'vk_compute_pipeline.cpp').read_text(encoding='utf-8')
        self.assertIn('.pNext = instance.IsSubgroupSize64Supported() ? &subgroup_size_ci : nullptr',
                      source)
        self.assertIn('.requiredSubgroupSize = 64', source)

    def test_wave64_lowering_still_only_targets_compute(self):
        source = (RECOMPILER / 'ir' / 'passes' / 'lower_wave64_pass.cpp').read_text(encoding='utf-8')
        self.assertIn('program.info.hw_stage != HwStage::Compute || profile.subgroup_size == 64',
                      source)

    def test_flat_is_left_out_only_for_vertex_inputs(self):
        source = (RECOMPILER / 'backend' / 'spirv' / 'spirv_emit_context.cpp').read_text(encoding='utf-8')
        self.assertIn('const bool flat_builtins = sw_stage != SwStage::Vertex;', source)
        body = source[source.index('void EmitContext::DefineInputs()'):]
        body = body[:body.index('switch (sw_stage)')]
        self.assertEqual(len(re.findall(r'if \(flat_builtins\)', body)), 2)


if __name__ == '__main__':
    unittest.main()
