// SPDX-License-Identifier: GPL-2.0-or-later
// Issue #27 diagnostics: developer-marked artifact capture (F7/F8/F10).
// Bounded, local, triggered only by the hotkeys; no continuous GPU readbacks.

#pragma once

#include <string>
#include "common/types.h"

namespace Vulkan::ArtifactCapture {

enum class Mark : int {
    Artifact = 0, ///< F7: the flecks are visible right now
    Clean = 1,    ///< F8: same scene, no flecks (reference)
    Now = 2,      ///< F10: capture immediately, no burst delay
};

/// True unless disabled with ORDER1886_ARTIFACT_HOTKEY=0.
bool Enabled();

/// Hotkey entry (called by the overlay's SDL event pump).
void Request(Mark mark);

/// Presenter: number of frames still to dump for the active burst (0 = none).
/// Each call with WantDump() true claims one frame; FrameDumped() finishes it.
bool WantDump();
int DumpIndex(); ///< frames already claimed by the active burst
void FrameDumped(u64 display_address);
std::string DumpDir();
int CompletedPackages();          ///< bursts whose manifest has been written
std::string LastPackage();        ///< directory of the most recent completed package

/// Presenter bookkeeping for the frame ring (no GPU work).
void NotePresent(u64 timestamp_ns, u64 buffer_address, bool loading);

/// Rasterizer bookkeeping for the draw ring (plain integers, no GPU work).
void NoteDraw(u64 vs_hash, u64 fs_hash, u32 indices, u32 instances, bool indexed, bool indirect,
              u32 samples, bool depth_test, bool depth_write, u32 depth_func, bool guest_bias,
              u32 width, u32 height, bool read_only_depth, u64 index_address, u32 first_vertex,
              u32 first_instance, u32 scissor_x, u32 scissor_y);

} // namespace Vulkan::ArtifactCapture
