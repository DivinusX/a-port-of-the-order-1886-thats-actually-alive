// SPDX-License-Identifier: GPL-2.0-or-later
// PROJECT SMOOTH, private research build: Native Shader Look-Ahead, level 1 (docs/smooth/SMOOTH02_LOOKAHEAD_DESIGN.md) and
// level 2 (docs/smooth/SMOOTH06_LEVEL2_BUILD.md).
//
// Holds the shaders whose analysis (level 2: whole translation) began when the game handed over the commands that use them.
// The game's thread adds them in the order of the commands, a few workers prepare them in that order, and the command thread
// takes each one when a draw needs it. Whatever is not here, not started (level 1), late or no longer fits goes the engine's
// own way: Take() returns nothing.
//
// Lock order: this mutex is never held while a shader is prepared or thrown away.
#pragma once

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Vulkan {

template <typename Work>
class ShaderLookAhead {
public:
    using Clock = std::chrono::steady_clock;

    struct Limits {
        unsigned workers = 2;
        size_t queued = 256;  ///< not started yet; a scene can need 300 new pixel shaders in one frame
        size_t prepared = 32; ///< in work or finished, each holds megabytes
        /// A finished one nobody has taken by then is thrown away with the next new shader or the next one taken.
        Clock::duration keep = std::chrono::seconds{10};
        size_t bytes = ~size_t{0};                       ///< of the finished ones together, as Calls::size tells
        /// A draw waits no longer than this, then it goes its own way. A worker that has not come back by then counts as
        /// stuck; when all are, no draw waits any more and nothing is added.
        Clock::duration patience = Clock::duration::max();
        bool wait_unbegun = false; ///< a draw waits for one nobody has begun, too: it goes in front of the others
    };
    struct Calls {
        std::function<void(unsigned worker)> start; ///< on each worker, once
        std::function<void(Work&)> prepare;         ///< on a worker; an exception makes this one useless, nothing more
        /// On the same worker, after the shader can be taken: it may be in use elsewhere already.
        std::function<void(Work&)> after;
        /// The command thread waits for this worker (true, with the lock held), or no longer (false, by the worker).
        std::function<void(unsigned worker, bool urgent)> priority;
        std::function<size_t(const Work&)> size; ///< on a worker, of a finished one
    };
    enum class Found : uint32_t { Nothing, NotStarted, Unfit, Failed, Ready, Waited, Late = 7 }; ///< 6: PipelineCache
    struct Taken {
        std::shared_ptr<Work> work; ///< only with Ready and Waited
        Found found = Found::Nothing;
        std::chrono::nanoseconds waited{};
    };
    struct Counters {
        uint64_t added = 0, refused = 0, expired = 0, late = 0;
        size_t most_queued = 0, most_prepared = 0, most_bytes = 0;
    };

    ShaderLookAhead(Limits limits_, Calls calls_) : limits{limits_}, calls{std::move(calls_)} {
        finished.reserve(limits.prepared + limits.workers); // so that a worker needs no memory to say that it is done
        for (unsigned i = 0; i < limits.workers; ++i) {
            workers.emplace_back([this, i] { Worker(i); });
        }
    }
    ~ShaderLookAhead() {
        Stop();
    }
    ShaderLookAhead(const ShaderLookAhead&) = delete;
    ShaderLookAhead& operator=(const ShaderLookAhead&) = delete;

    /// True when nothing has to be added for this program: it is here already.
    bool Contains(uint64_t program) {
        std::scoped_lock lock{mutex};
        return entries.contains(program);
    }

    /// False when there is no room. What is queued already is needed sooner, so the new one has to wait outside.
    bool Add(uint64_t program, std::shared_ptr<Work> work) {
        Unwanted unwanted;
        {
            std::scoped_lock lock{mutex};
            Expire(unwanted);
            if (entries.contains(program)) {
                return true;
            }
            if (!Accepts()) {
                ++counters.refused;
                return false;
            }
            auto entry = std::make_shared<Entry>(program, std::move(work));
            entries.emplace(program, entry);
            queue.push_back(std::move(entry));
            ++counters.added;
            counters.most_queued = std::max(counters.most_queued, queue.size());
        }
        more.notify_one();
        return true;
    }

    /// Whether Add() would find room; saves describing a shader for nothing.
    bool HasRoom() {
        Unwanted unwanted;
        std::scoped_lock lock{mutex};
        Expire(unwanted); // else a full table would wait for the command thread to make room
        return Accepts();
    }

    /// Finished and still here.
    bool IsReady(uint64_t program) {
        std::scoped_lock lock{mutex};
        const auto place = entries.find(program);
        return place != entries.end() && place->second->state == State::Ready;
    }

    /// The draw needs this program now. `fits(work)` compares what the work was begun with against the draw, before any
    /// waiting. In every case the program is gone from here afterwards.
    template <typename Fits>
    Taken Take(uint64_t program, const Fits& fits) {
        Unwanted unwanted;
        std::unique_lock lock{mutex};
        const auto place = entries.find(program);
        if (place == entries.end()) {
            return {};
        }
        const auto entry = place->second;
        entries.erase(place);
        if (entry->state == State::Queued) {
            std::erase(queue, entry);
            if (!limits.wait_unbegun || stopping || stuck >= limits.workers) {
                unwanted.push_back(entry);
                return {.found = Found::NotStarted};
            }
        }
        Taken out;
        if (entry->state == State::Failed) {
            out.found = Found::Failed; // its work is gone
        } else if (!fits(std::as_const(*entry->work))) {
            out.found = Found::Unfit; // still running: its worker throws it away
        } else {
            out.found = Found::Ready;
            if (entry->state < State::Ready) {
                if (entry->state == State::Queued) {
                    entry->needed = true;
                    queue.push_front(entry);
                    more.notify_one();
                }
                const auto begin = Clock::now();
                Wait(lock, *entry, begin);
                out.waited = Clock::now() - begin;
                out.found = Found::Waited;
            }
            if (entry->state == State::Queued) { // the end of the game, or no worker was free for so long
                std::erase(queue, entry);
                out.found = stopping ? Found::NotStarted : Found::Late;
            } else if (entry->state == State::Running) {
                out.found = Found::Late;
            } else if (entry->state == State::Failed) {
                out.found = Found::Failed;
            } else {
                out.work = entry->work;
            }
        }
        if (std::erase(finished, entry)) {
            Release(*entry);
        }
        unwanted.push_back(entry);
        Expire(unwanted); // last: the one the draw needs now is not too old for it
        return out;
    }

    /// Finishes what is in work and drops the rest.
    void Stop() {
        {
            std::scoped_lock lock{mutex};
            stopping = true;
        }
        more.notify_all();
        done.notify_all(); // a draw may wait for one nobody will begin now
        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        std::scoped_lock lock{mutex};
        queue.clear();
        finished.clear();
        entries.clear();
        prepared = bytes = 0;
    }

    Counters Read() {
        std::scoped_lock lock{mutex};
        return counters;
    }

private:
    enum class State : uint8_t { Queued, Running, Ready, Failed };
    struct Entry {
        Entry(uint64_t program_, std::shared_ptr<Work> work_) : program{program_}, work{std::move(work_)} {}
        const uint64_t program;
        std::shared_ptr<Work> work; ///< null when it has failed
        State state = State::Queued;
        bool urgent = false;
        bool needed = false; ///< a draw waits for it: begun even when there is no room
        bool late = false;   ///< nobody waits for it any more, its worker counts as stuck
        unsigned worker = 0;
        size_t bytes = 0;
        Clock::time_point finished_at{};
    };
    using Unwanted = std::vector<std::shared_ptr<Entry>>; ///< declared before the lock, so it dies after it

    bool Accepts() const {
        return !stopping && stuck < limits.workers && queue.size() < limits.queued;
    }

    /// One of the finished ones is gone.
    void Release(const Entry& entry) {
        --prepared;
        bytes -= entry.bytes;
        more.notify_all();
    }

    /// Until `entry` is finished, the game ends before it was begun, or the patience is over.
    void Wait(std::unique_lock<std::mutex>& lock, Entry& entry, Clock::time_point begin) {
        const auto over = [&] { return entry.state >= State::Ready || stopping && entry.state == State::Queued; };
        entry.urgent = true;
        calls.priority(entry.worker, true);
        if (limits.patience == Clock::duration::max()) {
            done.wait(lock, over);
            return;
        }
        // Told again and again: a worker that has just finished another one may lower itself after it was raised here.
        while (!done.wait_for(lock, std::chrono::milliseconds{5}, over)) {
            if (Clock::now() - begin >= limits.patience) {
                ++counters.late;
                // It stood in front of the queue, so whoever works now has worked for all this time.
                for (auto& other : running) {
                    if (other && !other->late && (other.get() == &entry || entry.state == State::Queued)) {
                        other->late = true;
                        ++stuck;
                    }
                }
                calls.priority(entry.worker, false);
                return;
            }
            calls.priority(entry.worker, true);
        }
    }

    void Expire(Unwanted& unwanted) {
        const auto now = Clock::now();
        size_t old = 0;
        for (; old < finished.size() && now - finished[old]->finished_at >= limits.keep; ++old) {
            entries.erase(finished[old]->program);
            Release(*finished[old]);
            unwanted.push_back(std::move(finished[old]));
            ++counters.expired;
        }
        finished.erase(finished.begin(), finished.begin() + ptrdiff_t(old));
    }

    void Worker(unsigned index) {
        if (calls.start) {
            calls.start(index);
        }
        for (;;) {
            std::shared_ptr<Entry> entry;
            {
                std::unique_lock lock{mutex};
                more.wait(lock, [&] {
                    return stopping || !queue.empty() && (queue.front()->needed || prepared < limits.prepared && bytes < limits.bytes);
                });
                if (stopping) {
                    return;
                }
                entry = std::move(queue.front());
                queue.pop_front();
                entry->state = State::Running;
                entry->worker = index;
                running[index] = entry;
                counters.most_prepared = std::max(counters.most_prepared, ++prepared);
            }
            bool good = true;
            try {
                calls.prepare(*entry->work);
                entry->bytes = calls.size ? calls.size(*entry->work) : 0;
            } catch (...) {
                good = false;
            }
            bool urgent;
            std::shared_ptr<Work> useless; // dies without the lock
            {
                std::scoped_lock lock{mutex};
                if (!good) {
                    useless = std::move(entry->work);
                }
                urgent = entry->urgent;
                stuck -= entry->late;
                running[index].reset();
                entry->state = good ? State::Ready : State::Failed;
                entry->finished_at = Clock::now();
                const auto place = entries.find(entry->program);
                if (place != entries.end() && place->second == entry) {
                    finished.push_back(entry);
                    counters.most_bytes = std::max(counters.most_bytes, bytes += entry->bytes);
                } else { // taken by a thread that waits, or no longer wanted
                    --prepared;
                }
            }
            done.notify_all();
            useless.reset();
            if (urgent) {
                calls.priority(index, false); // not before: a thread that lowers itself can lose its processor at once
            }
            if (good && calls.after) {
                calls.after(*entry->work);
            }
        }
    }

    const Limits limits;
    const Calls calls;
    std::mutex mutex;
    std::condition_variable more, done; ///< something to do for a worker; a shader is finished
    std::unordered_map<uint64_t, std::shared_ptr<Entry>> entries; ///< everything that can still be taken
    std::deque<std::shared_ptr<Entry>> queue;                     ///< oldest first
    std::vector<std::shared_ptr<Entry>> finished;                 ///< the same, never longer than reserved
    std::vector<std::shared_ptr<Entry>> running{limits.workers};  ///< by worker
    size_t prepared = 0;                                          ///< running and finished
    size_t bytes = 0;                                             ///< of the finished ones
    unsigned stuck = 0;                                           ///< workers whose shader came too late and is not finished yet
    bool stopping = false;
    Counters counters;
    std::vector<std::thread> workers;
};

} // namespace Vulkan
