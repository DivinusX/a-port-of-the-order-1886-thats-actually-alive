// SPDX-License-Identifier: GPL-2.0-or-later
// Rules of the compute pipe (ORDER1886_COMPUTE_PIPE, liverpool.cpp) that need no renderer.
#pragma once

#include <span>
#include <string>
#include "video_core/amdgpu/pm4_cmds.h"

namespace AmdGpu {

/// The parts an ORDER1886_COMPUTE_PIPE value turns on; anything unknown turns on none.
inline std::string ParseComputeParts(const char* value) {
    const std::string parts = value ? value : "";
    if (parts == "1") {
        return "abcdefg";
    }
    return parts.find_first_not_of("abcdefg") == std::string::npos ? parts : std::string{};
}

/// Whole packet, header included.
inline u32 PacketBytes(const PM4Header& header) {
    return (header.type3.NumWords() + 1) * sizeof(u32);
}

inline bool HasImmediateLabel(const PM4CmdReleaseMem& release) {
    return release.data_sel.Value() == DataSelect::Data32Low ||
           release.data_sel.Value() == DataSelect::Data64;
}

/// Whether the compute packet at the front of `acb` may run while the draw recording thread is
/// still busy. Packets that write a label here wait themselves unless their part is on.
inline bool ComputePacketPipelined(std::span<const u32> acb, bool pipe_dma) {
    const auto& header = *reinterpret_cast<const PM4Header*>(acb.data());
    if (header.type != 3 || PacketBytes(header) > acb.size_bytes()) {
        return false;
    }
    switch (header.type3.opcode) {
    case PM4ItOpcode::Nop:
    case PM4ItOpcode::SetShReg:
    case PM4ItOpcode::SetQueueReg:
    case PM4ItOpcode::DispatchDirect:
    case PM4ItOpcode::DispatchIndirect:
    case PM4ItOpcode::AcquireMem:
    case PM4ItOpcode::EventWrite:
    case PM4ItOpcode::WaitRegMem:
    case PM4ItOpcode::WriteData:
    case PM4ItOpcode::IndirectBuffer:
        return true;
    case PM4ItOpcode::DmaData:
        return pipe_dma;
    case PM4ItOpcode::ReleaseMem:
        return HasImmediateLabel(reinterpret_cast<const PM4CmdReleaseMem&>(header));
    default:
        return false;
    }
}

} // namespace AmdGpu
