# **Ideam Core 4.7 — Tasks & Memory Architecture Upgrade Plan**

# **Executive Summary**

Ideam Core's **Memory** (`src/core/memory/`) and **Tasks** (`src/core/tasks/`) plugins already establish a strong C++26 Data-Oriented Design (DOD) foundation: a unified `MemoryManagerDOD`, cache-line-aligned `MemoryGrantPOD` tokens, element-level atomic write masks, zero-overhead Views/Strategies, and first-class Vulkan/RenderingDevice compute integration.

This plan addresses the three highest-leverage engineering bottlenecks remaining in the current Godot 4.7 GDExtension codebase:

1. **Multi-Core Execution:** Wiring Godot's [WorkerThreadPool](https://docs.godotengine.org/en/stable/classes/class_workerthreadpool.html) into `TaskGraphDOD` so wave nodes—and optionally large single-node buffers—execute in parallel across CPU cores.  
2. **Predictable SIMD Codegen:** Adding target-ISA and vectorization-report flags to `SConstruct` (with a full guide explaining what each flag does), plus code-level pointer-aliasing and alignment hardening in `AOSOAView` and `T_Logic` kernels.  
3. **Zero-Rebase Buffer Management:** Implementing a Free-Block Sub-Allocator inside `MemoryManagerDOD` and wiring up `TaskGraphDOD::_process_tier1_commands()` so individual buffers can be freed, shrunk, grown, or relocated inside the Master Block without triggering a full `_rebase_master_block_unlocked()`.

## **Recommended Rollout Roadmap**

| Phase | Focus Area | Primary Files | Key Outcome |
| :---- | :---- | :---- | :---- |
| **Phase 1** | SIMD Build Flags & Diagnostics | `SConstruct`, `src/core/memory/views/aosoa_view.h` | Unlock 256-bit AVX2/FMA codegen, add opt-in vectorization reports, and eliminate silent scalar fallbacks. |
| **Phase 2** | `WorkerThreadPool` Wave Dispatch | `src/core/tasks/task_graph_dod.h/.cpp`, `src/core/tasks/sub_graph_task.h`, `src/core/tasks/i_native_task.h` | Run independent `NATIVE_CPU` and `QUERY_CULLER` wave nodes in parallel while keeping `COMPUTE_GPU` and `GODOT_REFLECTION` thread-safe. |
| **Phase 3** | Free-Block Sub-Allocator & Tier 1 Commands | `src/core/memory/memory_manager_dod.h/.cpp`, `src/core/memory/memory_graph_dod.cpp`, `src/core/tasks/task_graph_command_pod.h` | Enable `free_buffer()` and `resize_buffer()` with localized relocation and targeted grant invalidation. |
| **Phase 4** | Editor Telemetry & Graph Lints | `src/godot/memory/memory_ribbon.cpp`, `src/godot/memory/memory_profiler.cpp`, `src/godot/tasks/task_graph_edit.cpp` | Visualize free-block fragmentation and warn users about slow graph topologies before runtime. |

---

# **Part 1: Supporting Godot's `WorkerThreadPool` in Tasks & Memory**

## **1.1 Current State & Why the Foundation Is Ready**

In `src/core/tasks/task_graph_dod.cpp`, `TaskGraphDOD::_batch_execute_wave()` currently iterates through `p_nodes` in a single-threaded `for` loop. However, most of the hard concurrency prerequisites already exist:

* `MemoryManagerDOD::allocate_transient()` uses a lock-free `std::atomic<size_t>` compare-and-swap loop.  
* `MemoryManagerDOD` tracks concurrent writes at element granularity via `std::atomic_ref<uint64_t>` on `active_write_masks` and `global_unclaimed_masks`.  
* `MemoryGrantPOD` (576 bytes) and `MemoryGrantHeavyPOD` (1088 bytes) are aligned to 64-byte cache lines (`GRANT_CACHE_LINE`), preventing false sharing across worker threads.  
* Each node in a wave already receives its own `wave_workspaces[i]` pointer and `tier2_meta[i]` command buffer.

## **1.2 Step-by-Step Implementation Plan**

### **Step 1: Partition Wave Nodes by Execution Domain**

A single wave (`WaveInfo`) can contain a mix of `TaskTypeDOD` types. Only `NATIVE_CPU` and `QUERY_CULLER` nodes are safe to run on background threads:

* **Parallel CPU bucket (`NATIVE_CPU`, `QUERY_CULLER`):** Dispatch via [WorkerThreadPool::add\_group\_task()](https://docs.godotengine.org/en/stable/classes/class_workerthreadpool.html).  
* **GPU Compute bucket (`COMPUTE_GPU`):** Must be recorded sequentially into Godot's `RenderingDevice` compute list (`compute_list_begin()` / `compute_list_end()`). Run this bucket on the calling thread *concurrently* while worker threads execute the CPU bucket, then wait on the CPU group task.  
* **Main-Thread Reflection bucket (`GODOT_REFLECTION`):** Calls `godot::Object::call()`, which touches the SceneTree and is not thread-safe by default. Execute these on the calling thread after or alongside the GPU compute list.

### **Step 2: Zero-Allocation Wave Dispatch Bridge**

Godot's [WorkerThreadPool::add\_group\_task()](https://docs.godotengine.org/en/stable/classes/class_workerthreadpool.html) accepts a `godot::Callable` and an `elements` count, invoking the callable with an `int32_t index` from `0` to `elements - 1`, followed by `wait_for_group_task_completion(group_id)`.

* **Avoid per-frame allocations:** Store a reusable `WaveDispatchState` struct on `TaskGraphDOD` holding raw pointers (`const NodeID* cpu_nodes`, `void** workspaces`, `TaskSelectionCommandPOD* tier2`, `double delta`) and a pre-bound `Callable` on `TaskGraphHost` (or a tiny `RefCounted` dispatcher helper) that indexes directly into `WaveDispatchState` by `p_element_index`.  
* **Add an inline fast-path threshold:** Per [Godot's WorkerThreadPool documentation](https://docs.godotengine.org/en/stable/classes/class_workerthreadpool.html), offloading cheap work to threads can *hurt* performance due to thread wake-up and synchronization latency. If `cpu_node_count <= 1` (and the node does not request intra-task parallel slicing), execute directly on the calling thread without touching `WorkerThreadPool`.

```
// Sketch for TaskGraphDOD::_batch_execute_wave()
if (cpu_indices.size() > 1 && worker_dispatch_callable.is_valid()) {
    // 1. Kick off parallel CPU tasks on WorkerThreadPool
    int64_t group_id = godot::WorkerThreadPool::get_singleton()->add_group_task(
        worker_dispatch_callable,
        static_cast<int32_t>(cpu_indices.size()),
        -1,     // auto tasks_needed
        true,   // high_priority for frame-critical simulation waves
        "IdeamTaskGraphWave"
    );

    // 2. Overlap GPU compute list recording & main-thread reflection on the calling thread
    _record_gpu_compute_bucket(gpu_indices);
    _execute_reflection_bucket(reflection_indices, p_delta);

    // 3. Barrier: wait for all CPU workers in this wave before Tier 2 resolution
    godot::WorkerThreadPool::get_singleton()->wait_for_group_task_completion(group_id);
} else {
    // Inline single-thread fast path (zero thread wake-up overhead)
    _execute_cpu_bucket_inline(cpu_indices, p_delta, p_workspaces);
    _record_gpu_compute_bucket(gpu_indices);
    _execute_reflection_bucket(reflection_indices, p_delta);
}
```

### **Step 3: Fix Transient Arena Contention for Concurrent `SubGraphTask`s**

**Critical Bug to Prevent:** In `src/core/tasks/sub_graph_task.h` (lines 113–119), `SubGraphTask::execute()` currently saves manager-\>get\_transient\_mark(), runs child\_graph-\>execute\_graph\_dod() (which calls `manager->reset_transient()`), and restores the mark. On a single thread this works; on multiple threads, a child graph calling reset\_transient() will wipe out the transient workspaces of sibling nodes running concurrently in the parent wave\!

* **Fix:** Give each wave node (including `SubGraphTask`) a pre-allocated **sub-arena slice** (`TransientSlice { uint8_t* ptr; size_t capacity; size_t used; }`) inside `TaskContextPOD`, or give each `TaskGraphDOD` its own lightweight transient bump cursor carved from `MemoryManagerDOD` during the single-threaded pre-wave pass. Never call global `manager->reset_transient()` from inside a nested `SubGraphTask`.  
* **Deadlock Warning:** Per [Godot's WorkerThreadPool documentation](https://docs.godotengine.org/en/stable/classes/class_workerthreadpool.html), awaiting a new task from inside an already-running worker task can risk deadlocks (`ERR_BUSY`) if the pool is saturated. Therefore, nested `SubGraphTask`s executing on a worker thread should run their child waves inline (check `WorkerThreadPool::get_caller_task_id() != -1` before spawning nested group tasks).

### **Step 4: Intra-Task Parallelism (Slicing Large Single-Node Waves)**

Many real graphs have a single heavy node in a wave (e.g., Euler integration on 100,000 entities). Wave-level parallelism alone only uses 1 core for that wave.

* Add two optional virtual hooks to `INativeTask` (`src/core/tasks/i_native_task.h`):  
  * `virtual bool supports_parallel_range() const { return false; }`  
  * `virtual void execute_range(const TaskContextPOD& p_context, int64_t p_start, int64_t p_count) { execute(p_context); }`  
* When a wave has a single `NATIVE_CPU` node with `supports_parallel_range() == true` and `element_count >= PARALLEL_MIN_ELEMENTS` (e.g., 2,048), split the range into cache-line-aligned chunks (multiples of 64 elements or `AOSOAView::lane_width`) and dispatch those chunks via `WorkerThreadPool::add_group_task()`.

---

# **Part 2: SIMD Architecture Improvements & `SConstruct` Compiler Flags**

## **2.1 Why SIMD Isn't Happening Automatically Today**

Looking at `SConstruct`, the build currently sets `-std=c++26` (GCC/Clang) or `/std:c++latest` (MSVC), plus `/bigobj` on Windows—but **no SIMD instruction-set flags** and **no vectorization diagnostic flags**.

By default on x86-64, MSVC, GCC, and Clang compile for baseline SSE2 (128-bit registers introduced in 2003, processing only 4 float32 values at a time). Even though `transform_logic_sub_registry.h` defines `AOSOA_Tight_AVX2` (32-byte lanes) and `AOSOA_Tight_AVX512` (64-byte lanes), the compiler is **not allowed** to emit 256-bit AVX2 or FMA instructions unless you explicitly permit it in `SConstruct`.

## **2.2 Teaching Guide: What the `SConstruct` SIMD Flags Mean & Do**

| Flag (GCC/Clang) | Flag (MSVC) | What It Means & Does | When to Use It |
| :---- | :---- | :---- | :---- |
| **`-mavx2`** ([GCC x86 Options](https://gcc.gnu.org/onlinedocs/gcc/x86-Options.html)) | **`/arch:AVX2`** ([Microsoft Learn `/arch (x64)`](https://learn.microsoft.com/en-us/cpp/build/reference/arch-x64?view=msvc-170)) | Unlocks 256-bit YMM vector registers (8 `float32` or 4 `float64` per instruction—2x SSE2 throughput) and 3-operand VEX instruction encoding (fewer register-to-register `mov` copies). | Default for modern desktop x86-64 builds (virtually all Intel Haswell 2013+ and AMD Excavator/Ryzen CPUs). |
| **`-mfma`** ([GCC x86 Options](https://gcc.gnu.org/onlinedocs/gcc/x86-Options.html)) | *(Included in `/arch:AVX2`)* | Enables **Fused Multiply-Add** (`a * b + c` in one instruction with a single rounding step). Cuts instruction count and improves precision in physics, transforms, and noise math. | Always pair with `-mavx2` on GCC/Clang. |
| **`-mavx512f`** | **`/arch:AVX512`** | Unlocks 512-bit ZMM registers (16 `float32` per instruction) and hardware opmask registers (great for masked bitset selections\!). | Opt-in build target only; not supported on many consumer CPUs (e.g., Intel 12th–14th Gen desktop chips lack AVX-512). |
| **`-march=native`** | *(No direct equivalent)* | Tells GCC/Clang to detect your *local* CPU and enable every instruction it has. | **Local profiling/benchmarking only.** Never ship binaries built with this—they will crash (`SIGILL`) on older CPUs. |
| **`-O3`** (or `-O2 -ftree-vectorize`) | **`/O2`** | Enables the compiler's auto-vectorizer pass. Without optimization enabled (e.g., in `target=editor` debug builds), loops stay scalar. | Ensure release/template\_release builds use `-O3` / `/O2`. |
| **`-Rpass=loop-vectorize`**, **`-Rpass-missed=loop-vectorize`**, **`-Rpass-analysis=loop-vectorize`** ([LLVM Vectorizers](https://llvm.org/docs/Vectorizers.html)) | **`/Qvec-report:2`** ([Microsoft Learn `/Qvec-report`](https://learn.microsoft.com/en-us/cpp/build/reference/qvec-report-auto-vectorizer-reporting-level?view=msvc-170)) | **Your C++ equivalent of Unity's Burst Inspector.** Prints which loops successfully vectorized, which ones failed, and *why* (e.g., pointer aliasing, complex branching, or non-contiguous stride). For GCC, use **`-fopt-info-vec-optimized`** and **`-fopt-info-vec-missed`** ([GCC Developer Options](https://gcc.gnu.org/onlinedocs/gcc/Developer-Options.html)). | Toggle on via an SCons flag (`vec_report=yes`) whenever auditing hot `T_Logic` kernels. |
| **`-ffp-contract=fast`** *(safer than `-ffast-math`)* | **`/fp:precise`** with FMA *(safer than `/fp:fast`)* | Allows the compiler to fuse `a * b + c` into FMA without breaking IEEE-754 `NaN`/`Inf` handling. Full `-ffast-math` / `/fp:fast` lets the compiler reorder floating-point additions (helping horizontal reductions) but can break `std::isnan()`, determinism, and physics stability. | Use `-ffp-contract=fast` globally; reserve `-ffast-math` / `/fp:fast` for opt-in non-deterministic math files only. |

### **Recommended `SConstruct` Addition**

Add two SCons CLI variables (`simd` and `vec_report`) so you can switch targets cleanly without editing build files:

```py
# Add to SConstruct after godot-cpp env setup
simd_mode = ARGUMENTS.get("simd", "avx2")          # sse2 | avx2 | avx512 | native
vec_report = ARGUMENTS.get("vec_report", "no")     # yes | no

is_x86 = env.get("arch", "x86_64") in ("x86_64", "x86_32")

if is_x86:
    if env.get("is_msvc", False):
        if simd_mode == "avx2":
            env.Append(CXXFLAGS=["/arch:AVX2"])
        elif simd_mode == "avx512":
            env.Append(CXXFLAGS=["/arch:AVX512"])
        if vec_report == "yes":
            env.Append(CXXFLAGS=["/Qvec-report:2"])
    else:
        if simd_mode == "avx2":
            env.Append(CXXFLAGS=["-mavx2", "-mfma"])
        elif simd_mode == "avx512":
            env.Append(CXXFLAGS=["-mavx512f", "-mavx512dq", "-mavx512vl", "-mfma"])
        elif simd_mode == "native":
            env.Append(CXXFLAGS=["-march=native"])

        if vec_report == "yes":
            if "clang" in str(env.get("CXX", "")).lower():
                env.Append(CXXFLAGS=[
                    "-Rpass=loop-vectorize",
                    "-Rpass-missed=loop-vectorize",
                    "-Rpass-analysis=loop-vectorize",
                ])
            else:
                env.Append(CXXFLAGS=["-fopt-info-vec-optimized", "-fopt-info-vec-missed"])
```

*(Note: On ARM64 / Apple Silicon, 128-bit NEON SIMD is already part of the baseline ISA and enabled automatically.)*

## **2.3 Code-Level SIMD Hardening (`AOSOAView` & Hot Kernels)**

Flags unlock the hardware, but C++ compilers still refuse to vectorize if they cannot *prove* safety. Four targeted code upgrades will dramatically improve auto-vectorization rates:

1. **Add a Portable `IDEAM_RESTRICT` Macro:** Define `#define IDEAM_RESTRICT __restrict` (MSVC) / `__restrict__` (GCC/Clang) in `memory_common.h`. Because `MemoryGrantPOD` already guarantees disjoint write ranges, marking `T* IDEAM_RESTRICT dst` and `const T* IDEAM_RESTRICT src` inside hot `T_Logic` loops proves to the compiler that buffers do not overlap—eliminating runtime alias-check branches.  
2. **Use `std::assume_aligned<64>()`:** `MemoryManagerDOD::configure_buffer_columns()` already aligns `SOA` columns and `TILED_SOA` strides to 64-byte cache lines. Wrapping `head_ptr` with `std::assume_aligned<64>(head_ptr)` inside `AOSOAView::get_lane()` lets the compiler emit aligned vector loads/stores and skip scalar alignment-prologue loops.  
3. **Hoist `SelectionMode` Dispatch Outside Hot Loops:** In `src/core/memory/views/aosoa_view.h`, calling `selection.is_selected()` per element creates a `switch` on `SelectionMode` inside the inner loop. Instead, branch *once* at the top of `execute()`:  
   * `SelectionMode::RANGE` \-\> pure contiguous pointer loop (`for (int64_t i = 0; i < count; ++i)`) that auto-vectorizes cleanly.  
   * `SelectionMode::DENSE` \-\> iterate 64-bit bitset words; if `word == ~0ULL` (all 64 active), take the contiguous SIMD fast path for those 64 elements; otherwise use `std::countr_zero(word)` to skip inactive elements without branch mispredictions.  
   * `SelectionMode::SPARSE` \-\> scalar/gather fallback.  
4. **Targeted Explicit SIMD for Top Bottlenecks:** For the 5–10 hottest built-in kernels (e.g., `EulerIntegrationTransformLogic`, `VectorFieldCurlNoiseTransformLogic`, `CpuLinearBlendSkinningTransformLogic`), consider adopting C++26 `<simd>` (`std::datapar`) or a lightweight header-only wrapper (like Highway or `xsimd`) once compiler support stabilizes, guaranteeing exact vector widths independent of auto-vectorizer heuristics.

---

# **Part 3: Dedicated Free-Block Sub-Allocator (Move & Resize Without Full Rebasing)**

## **3.1 The Current Scalability Bottleneck**

In `src/core/memory/memory_manager_dod.cpp`, `master_used` is a monotonic bump pointer:

* `create_buffer()` only appends to `master_used`; there is no `free_buffer()` or `resize_buffer()`.  
* Only `PAGED` buffers (`expand_paged_buffer()`) can grow into remaining headroom.  
* When `master_used + padding + p_size_bytes > master_capacity`, `_rebase_master_block_unlocked()` allocates a new master block, `memcpy`s every byte of every buffer, increments `global_version`, invalidates **all** active grants across all graphs, and marks **every** GPU buffer dirty for re-upload.

## **3.2 Architecture: Free-Block Table \+ Dedicated Slack Headroom**

### **Step 1: Add a Sorted Free-Block Table to `MemoryManagerDOD`**

Add a flat, cache-friendly vector of free ranges inside `MemoryManagerDOD`:

```
struct FreeBlock {
    size_t offset = 0;  // Byte offset from master_block_ptr
    size_t size   = 0;  // Byte length of the free slice
};
std::vector<FreeBlock> free_blocks; // Kept sorted by offset; coalesced on every free
```

Because most projects have tens to low hundreds of buffers (not millions of tiny `malloc`s), a sorted `std::vector<FreeBlock>` fits in L1 cache and scans in nanoseconds.

### **Step 2: Implement `free_buffer(uint32_t p_id)` with Immediate Coalescing**

1. Acquire `std::unique_lock<std::shared_mutex>` on `manager_rw_lock` (only valid during graph barrier / Tier 1 phase, never mid-wave).  
2. Free the buffer's `RenderingDevice` RID if valid, clear `id_to_index[p_id] = INVALID_ID`, and if it has a shadow buffer in `data_to_shadow_map[p_id]`, free the shadow buffer too.  
3. Insert `{ buf.memory_offset, buf.capacity_bytes }` into `free_blocks` in sorted `offset` order.  
4. **Coalesce neighbors:** If `prev.offset + prev.size == block.offset`, merge them; if `block.offset + block.size == next.offset`, merge them.  
5. **Tail trim:** If the last `FreeBlock` ends exactly at `master_used`, pop it and subtract its size from `master_used`—reclaiming contiguous tail headroom automatically.

### **Step 3: Upgrade `create_buffer()` to Reuse Free Blocks**

Before bumping `master_used`, scan `free_blocks` using **best-fit** (smallest free block where aligned\_offset \+ p\_size\_bytes \<= block.offset \+ block.size):

* If a block fits, split off any leading alignment gap (\>= 64 bytes) and trailing remainder (\>= 64 bytes) back into `free_blocks`.  
* If no free block fits, fall back to bumping `master_used` into the preallocated tail headroom.  
* Only if tail headroom is also exhausted does `_rebase_master_block_unlocked()` run.

### **Step 4: Implement `resize_buffer(uint32_t p_id, size_t p_new_size_bytes)` (Four-Tier Fast Path)**

This is the core mechanism that lets buffers grow or shrink **without** rebasing the entire Master Block:

1. **Case A — Shrink (`p_new_size_bytes < buf.capacity_bytes`):** Update `buf.capacity_bytes`, push the reclaimed trailing bytes into `free_blocks` (coalescing immediately), and increment **`buf.version++`** only. Zero `memcpy`, zero global invalidation.  
2. **Case B — In-Place Grow:** Check if a `FreeBlock` begins at `buf.memory_offset + buf.capacity_bytes` with sufficient size. If so, consume the needed bytes from that neighbor, update `buf.capacity_bytes`, and increment **`buf.version++`** only. Zero `memcpy`.  
3. **Case C — Localized Relocate (Using Free Blocks or Dedicated Slack Headroom):** Allocate a new slice of `p_new_size_bytes` via the best-fit `free_blocks` / tail headroom allocator, `std::memcpy` **only** `buf`'s existing bytes into the new offset, return the old `{ old_offset, old_capacity }` to `free_blocks`, update `buf.memory_offset`, increment **`buf.version++`** (leaving `global_version` unchanged\!), and set `buffer_dirty_flags[idx] |= 0x1` (re-uploading *only* that single buffer to VRAM).  
4. **Case D — Global Rebase Fallback:** Only if neither `free_blocks` nor tail headroom can hold `p_new_size_bytes` does `_rebase_master_block_unlocked()` execute.

**Dedicated Headroom Policy:** Reserve 20–25% of `master_capacity` as slack headroom at startup (or isolate volatile buffers into a dedicated `MemoryManagerDOD` via TaskGraphHost::setup\_isolated()). This guarantees Case C relocations succeed in O(1) without stalling static geometry or terrain buffers.

### **Step 5: Targeted Grant Re-Validation in `MemoryGraphDOD`**

In src/core/memory/memory\_graph\_dod.cpp, MemoryGrantPOD::is\_valid() already checks both `global_manager_version_ptr` AND per-part `buffer_version_at_issue`\! Comparing `part.buffer_version_at_issue` against the live `MemoryBufferPOD::version` in validate\_grants() ensures that Case A/B/C resizes re-bake only the grants touching the moved buffer, leaving every other node's grant untouched.

### **Step 6: Wire Up TaskGraphDOD::\_process\_tier1\_commands()**

Currently `TaskGraphDOD::_process_tier1_commands()` (`src/core/tasks/task_graph_dod.cpp`, lines 473–477) only calls meta.reset(), and sub\_graph\_task.h notes that mixing custom Tier 1 commands requires a consistent header size.

* Standardize a 16-byte header in `src/core/tasks/task_graph_command_pod.h`:

```
enum class Tier1CommandType : uint32_t {
    BUBBLE_SELECTION = 0x5E1EC710,
    RESIZE_BUFFER    = 0x5245535A,
    FREE_BUFFER      = 0x46524545,
    CREATE_BUFFER    = 0x43524541
};
struct Tier1CommandHeader {
    Tier1CommandType type;
    uint32_t byte_size;       // Total bytes including header for safe skipping
    uint32_t target_buffer_id;
    uint32_t reserved;
};
```

* At the end of `TaskGraphDOD::execute_graph_dod()`, walk each node's `tier1_meta` arena and dispatch `RESIZE_BUFFER` / `FREE_BUFFER` directly into `MemoryManagerDOD`, advancing `read_cursor += header->byte_size`. This gives tasks a safe, Unity-ECB-style deferred structural mutation path without touching memory mid-wave.

### **Step 7: Optional Incremental Compaction**

If fragmentation (`total_free_bytes / master_capacity`) exceeds a configurable threshold (e.g., 25%), expose MemoryManagerDOD::compact\_step(size\_t p\_max\_bytes\_budget) to slide 1–2 buffers per frame toward lower offsets via std::memmove, updating only those buffers' `version` counters so free space coalesces gradually without frame-time spikes.

---

# **Part 4: Editor Guardrails (TaskGraphEdit & MemoryProfiler)**

Because flexibility invites suboptimal user graphs, pair these backend upgrades with lightweight diagnostics in your existing Godot 4.7 editor plugins:

* **`MemoryRibbon` & `MemoryProfiler` (`src/godot/memory/`):** Render `free_blocks` as distinct hatched/muted gaps alongside active buffers and display a live **Fragmentation %** and **Rebase Count** counter so users can tune initial headroom visually.  
* **`TaskGraphEdit` Static Lints (`src/godot/tasks/`):** Highlight common performance traps directly on graph nodes before runtime:  
  * *Main-Thread Bottleneck:* `GODOT_REFLECTION` node sitting inside a multi-node parallel wave.  
  * *Underutilized Cores:* Long chain of 1-node waves where independent tasks were accidentally linked sequentially.  
  * *SIMD Mismatch:* `AOS` layout or `SPARSE` selection feeding an `AOSOAView`\-capable transform kernel.  
* **Wave Telemetry:** Track per-wave CPU worker time, GPU compute dispatch time, and Tier 1/Tier 2 command counts per tick so bottlenecks are immediately visible in the Inspector.

