// SPDX-License-Identifier: GPL-2.0-or-later
// Compute pipe rules: switch parsing, packet classes, and the packet copy that lost its last dword.
#undef NDEBUG
#include <cassert>
#include <cstddef>
#include "video_core/amdgpu/compute_pipe.h"

using namespace AmdGpu;

int main() {
    assert(ParseComputeParts(nullptr).empty() && ParseComputeParts("0").empty());
    assert(ParseComputeParts("off").empty() && ParseComputeParts("false").empty());
    assert(ParseComputeParts("1") == "abcdefg" && ParseComputeParts("ade") == "ade");

    // WriteData of one dword: header, control, address (2), data. All five go to the ring.
    u32 packet[8]{};
    auto& header = *reinterpret_cast<PM4Header*>(packet);
    header.type3 = PM4Type3Header(PM4ItOpcode::WriteData, 4 - 1);
    assert(PacketBytes(header) == offsetof(PM4CmdWriteData, data) + sizeof(u32));
    assert(ComputePacketPipelined({packet, 5}, false));
    assert(!ComputePacketPipelined({packet, 4}, false)); // split across the ring boundary

    header.type3 = PM4Type3Header(PM4ItOpcode::DmaData, 6 - 1);
    assert(ComputePacketPipelined(packet, true) && !ComputePacketPipelined(packet, false));
    header.type3 = PM4Type3Header(PM4ItOpcode::MemSemaphore, 2 - 1);
    assert(!ComputePacketPipelined(packet, true));

    header.type3 = PM4Type3Header(PM4ItOpcode::ReleaseMem, 7 - 1);
    auto& release = *reinterpret_cast<PM4CmdReleaseMem*>(packet);
    release.data_sel.Assign(DataSelect::Data32Low);
    assert(ComputePacketPipelined(packet, true));
    release.data_sel.Assign(DataSelect::GpuClock64);
    assert(!ComputePacketPipelined(packet, true));
}
