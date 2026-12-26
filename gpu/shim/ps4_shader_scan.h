// SPDX-License-Identifier: GPL-2.0-or-later
// Native Shader Look-Ahead command scanner (extracted without private SDM diagnostics).
// Walks submitted PM4 graphics command buffers on the submitting thread, tracks shader registers,
// and hands unseen pixel programs (code copy + register snapshot) to PipelineCache::PrepareShader().
#pragma once

#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

#include <tsl/robin_map.h>
#include <tsl/robin_set.h>

#include "ps4_toggles.h"
#include "video_core/amdgpu/pm4_cmds.h"
#include "video_core/amdgpu/regs.h"

namespace Ps4LookAhead {

/// Follows the game's commands and keeps the registers as they leave them.
class CommandReader {
protected:
    using Regs = AmdGpu::Regs;
    static constexpr uint32_t Words = 0x400;

    template <typename Draw, typename Compute>
    bool Walk(std::span<const uint32_t> commands, const Draw& draw, const Compute& compute, int depth) {
        using Op = AmdGpu::PM4ItOpcode;
        for (size_t at = 0; at < commands.size();) {
            const auto* header = reinterpret_cast<const AmdGpu::PM4Header*>(commands.data() + at);
            if (header->type == 2) {
                ++at;
                continue;
            }
            const size_t words = header->type3.NumWords();
            if (header->type != 3 || at + words >= commands.size()) {
                return false;
            }
            const uint32_t* const body = commands.data() + at + 1;
            const Op op = header->type3.opcode;
            if (op == Op::SetShReg || op == Op::SetContextReg) {
                const uint32_t reg = body[0] & 0xffff, values = uint32_t(words) - 1;
                if (values == 1 && reg < Words) [[likely]] {
                    regs.reg_array[(op == Op::SetShReg ? Regs::ShRegWordOffset : Regs::ContextRegWordOffset) + reg] = body[1];
                    at += 3;
                    continue;
                }
                if (words > 1 && reg + values <= Words) {
                    uint32_t* const to =
                        &regs.reg_array[(op == Op::SetShReg ? Regs::ShRegWordOffset : Regs::ContextRegWordOffset) + reg];
                    to[0] = body[1];
                    to[values - 1] = body[values];
                    if (values > 2) {
                        std::memcpy(to, body + 1, values * sizeof(uint32_t));
                    }
                }
                at += words + 1;
                continue;
            }
            switch (op) {
            case Op::ClearState: {
                const auto kept = regs.cs_program;
                regs.SetDefaults();
                regs.cs_program = kept;
                certain = true;
                break;
            }
            case Op::DrawIndex2:
            case Op::DrawIndexOffset2:
            case Op::DrawIndexAuto:
            case Op::DrawIndirect:
            case Op::DrawIndirectMulti:
            case Op::DrawIndirectCountMulti:
            case Op::DrawIndexIndirect:
            case Op::DrawIndexIndirectMulti:
            case Op::DrawIndexIndirectCountMulti:
                draw(header);
                break;
            case Op::DispatchDirect:
            case Op::DispatchIndirect:
                compute();
                break;
            case Op::SetUconfigReg: {
                const uint32_t reg = body[0] & 0xffff, values = uint32_t(words) - 1;
                if (words > 1 && reg + values <= Words) {
                    std::memcpy(&regs.reg_array[Regs::UconfigRegWordOffset + reg], body + 1, values * sizeof(uint32_t));
                }
                break;
            }
            case Op::IndirectBuffer: {
                const auto* called = reinterpret_cast<const AmdGpu::PM4CmdIndirectBuffer*>(header);
                if (depth == 4 || !Walk({called->Address<const uint32_t>(), called->ib_size}, draw, compute, depth + 1)) {
                    return false;
                }
                break;
            }
            default:
                break;
            }
            at += words + 1;
        }
        return true;
    }

    static const AmdGpu::BinaryInfo* Find(const uint32_t* code, const AmdGpu::BinaryInfo* before,
                                          std::array<uint32_t, 16>& head) {
        if (code[0] == 0xBEEB03FF) {
            const auto* info = reinterpret_cast<const AmdGpu::BinaryInfo*>(code + (uint64_t(code[1]) + 1) * 2);
            if (info->Valid()) {
                return info;
            }
        }
        if (before && before->Valid() && std::memcmp(code, head.data(), sizeof(head)) == 0) {
            return before;
        }
        std::memcpy(head.data(), code, sizeof(head));
        for (const uint32_t* at = code; at < code + 0x4000; ++at) {
            if (const auto* info = reinterpret_cast<const AmdGpu::BinaryInfo*>(at); info->Valid()) {
                return info;
            }
        }
        return nullptr;
    }

    Regs regs{};
    bool certain = true;
};

class Scanner : public CommandReader {
public:
    Scanner() {
        programs.reserve(4096);
        settled.reserve(4096);
    }

    void Forget() {
        std::scoped_lock lock{mutex};
        certain = false;
    }

    template <typename Known, typename Prepare>
    void Scan(std::span<const uint32_t> commands, uint32_t frame, const Known& known, const Prepare& prepare) {
        std::scoped_lock lock{mutex};
        drawn = {};
        sigjmp_buf recover;
        sigjmp_buf* const before = runtime_fault_recover;
        if (sigsetjmp(recover, 1)) {
            runtime_fault_recover = before;
            certain = false;
            return;
        }
        runtime_fault_recover = &recover;
        std::atomic_signal_fence(std::memory_order_seq_cst);
        const bool whole = Walk(commands, [&](const AmdGpu::PM4Header*) { Draw(frame, known, prepare); }, [] {}, 0);
        std::atomic_signal_fence(std::memory_order_seq_cst);
        runtime_fault_recover = before;
        if (!whole) {
            certain = false;
        }
    }

private:
    struct Program {
        const AmdGpu::BinaryInfo* info = nullptr;
        uint32_t frame = 0;
        bool settled = false;
        std::array<uint32_t, 16> head{};
    };

    template <typename Known, typename Prepare>
    void Draw(uint32_t frame, const Known& known, const Prepare& prepare) {
        if (!certain) {
            return;
        }
        const uint32_t* const reg = &regs.reg_array[offsetof(Regs, ps_program) / 4];
        const uint64_t address = (uint64_t(reg[1] & 0xff) << 32 | reg[0]) << 8;
        const uint32_t stages = regs.stage_enable.raw;
        if (address == drawn.address && stages == drawn.stages) {
            return;
        }
        drawn = {address, stages};
        using Vgt = AmdGpu::ShaderStageEnable;
        const bool made = stages == Vgt::Vs || stages == Vgt::EsGs || stages == Vgt::LsHs || stages == Vgt::LsHsEsGs;
        if (address && made) {
            See(address, frame, known, prepare);
        }
    }

    template <typename Known, typename Prepare>
    void See(uint64_t address, uint32_t frame, const Known& known, const Prepare& prepare) {
        Program& program = programs.try_emplace(address).first.value();
        const uint32_t last = program.frame;
        if (last == frame) {
            return;
        }
        program.frame = frame;
        if (program.settled && last + 1 == frame) {
            return;
        }
        const auto* const before = program.info;
        program.info = nullptr;
        program.settled = false;
        program.info = Find(reinterpret_cast<const uint32_t*>(address), before, program.head);
        const uint64_t hash = program.info ? program.info->shader_hash : 0;
        if (!hash) {
            return;
        }
        program.settled = settled.contains(hash);
        if (program.settled) {
            return;
        }
        const uint32_t met = known(hash);
        if (met == 1 || (met == 0 && !regs.stage_enable.hs_en && Hand(address, hash, *program.info, prepare))) {
            settled.insert(hash);
            program.settled = true;
        }
    }

    template <typename Prepare>
    bool Hand(uint64_t address, uint64_t hash, const AmdGpu::BinaryInfo& info, const Prepare& prepare) {
        const uint32_t bytes = info.length;
        if (bytes < 4 || bytes % 4 || address + bytes > reinterpret_cast<uint64_t>(&info)) {
            return true;
        }
        code.resize(bytes / 4);
        std::memcpy(code.data(), reinterpret_cast<const void*>(address), bytes);
        return prepare(hash, std::span<const uint32_t>{code}, std::as_const(regs));
    }

    std::mutex mutex;
    std::vector<uint32_t> code;
    struct {
        uint64_t address;
        uint32_t stages;
    } drawn{};
    tsl::robin_map<uint64_t, Program> programs;
    tsl::robin_set<uint64_t> settled;
};

} // namespace Ps4LookAhead
