# Cache Lab 实验报告

- 姓名：张泽宇
- 学号：24300200009
- 实验日期：2026 年 12 月 9 日

本文运行结果直接摘录自实际测试日志，原始输出保存在 `results/`。报告以文本形式展示编译和测试结果。

## 1. 实验目标与环境

本实验实现 LRU 缓存模拟器、优化矩阵转置与矩阵乘法，并通过黑盒读写探测缓存参数及策略。修改的提交文件为 `csim.c`、`trans.c`、`mul.c`、`solver.c`，未修改评分器、参考程序和评分阈值。

实验环境：x86_64 Linux，Ubuntu 26.04.1 LTS，GCC 15.2.0，Python 3.14.4，Valgrind 3.26.0。使用课程 Makefile，开启 `-Wall -Werror`；矩阵代码使用 `-O0`，Bonus 使用 `-O2`。本次 Valgrind 解压在临时目录，通过 PATH 和 VALGRIND_LIB 指定位置；通常安装 Valgrind 后无需设置这些变量。

性能测试采用 1 KiB 直接映射缓存：`s=5, E=1, b=5`，共 32 组，每块 32 字节，可容纳 8 个 int。评分统计来自课程测试程序生成并过滤后的访存轨迹，不等同于实际 CPU 的执行时间。

## 2. Part A：LRU 缓存模拟器

### 2.1 地址划分与数据结构

地址从低到高分为 b 位块内偏移、s 位组索引和其余 tag 位。每条缓存行记录有效位 `valid`、标记 `tag` 和最近访问时间 `last_used`。所有组使用连续分配的缓存行数组存储，第 set 组从 `cache + set * E` 开始。

组索引为 `(addr >> b) & ((1ULL << s) - 1)`，tag 为 `addr >> (s+b)`。实现对 `s=0` 和 `s+b=64` 分支处理，避免 C 语言中移位 64 位的未定义行为；`b=64` 时只能有 `s=0`，不会执行不合法的组索引移位。

### 2.2 访问过程

1. 增加全局逻辑时间，扫描对应组。
2. 找到有效且 tag 相同的行时记录 hit，并更新时间。
3. 未命中则记录 miss，优先填充无效行。
4. 如果组已满，选择 `last_used` 最小的行淘汰，同时记录 eviction。
5. 写入新 tag，并将该行标记为有效。

每次访问时间复杂度为 O(E)，缓存状态空间为 O(2^s × E)。已有轨迹解析器忽略 I 指令，把 M 操作处理为两次访问；第一次可能缺失，第二次命中。详细模式按要求输出 hit、miss 和 eviction。

### 2.3 验证

`./test-csim` 得到原始 27/27 分，折算 Part A 为 35/35。long.trace 的结果为 hits=265189、misses=21775、evictions=21743，与参考程序一致。额外 verbose 边界检查全部通过，包括 `(s,E,b)=(0,2,0)、(0,1,64)、(1,1,63)`。

另生成固定随机种子的 1500 条 64 位地址轨迹，对 6 种配置与参考程序逐项比较，输出均一致。原始记录见 `results/csim.txt` 和 `results/csim-extra.txt`。

实际运行输出：

```text
$ ./test-csim
Your simulator     Reference simulator
Points (s,E,b)    Hits  Misses  Evicts    Hits  Misses  Evicts
     3 (1,1,1)       9       8       6       9       8       6  traces/yi2.trace
     3 (4,2,4)       4       5       2       4       5       2  traces/yi.trace
     3 (2,1,4)       2       3       1       2       3       1  traces/dave.trace
     3 (2,1,3)     167      71      67     167      71      67  traces/trans.trace
     3 (2,2,3)     201      37      29     201      37      29  traces/trans.trace
     3 (2,4,3)     212      26      10     212      26      10  traces/trans.trace
     3 (5,1,5)     231       7       0     231       7       0  traces/trans.trace
     6 (5,1,5)  265189   21775   21743  265189   21775   21743  traces/long.trace
    27

Non-scoring checks (-v output)
  (4,1,4) traces/yi.trace  PASS
  (0,2,0) traces/csim-boundary.trace  PASS
  (0,1,64) traces/csim-boundary.trace  PASS
  (1,1,63) traces/csim-boundary.trace  PASS

TEST_CSIM_RESULTS=27
```

## 3. Part B：矩阵转置

### 3.1 基线的局部性问题

朴素实现顺序读取 A 的一行，但按列写入 B。B 的相邻写入地址跨越一整行，空间局部性较差。直接映射缓存还会出现 A、B 以及 B 不同行映射到同一组的冲突。

### 3.2 优化策略

**32×32：8×8 分块和整行暂存。** 每块内一次读取 A 的 8 个连续元素到局部标量，再写入 B。8 个 int 正好对应一个缓存块；先读后写避免输出对缓存的替换打断当前输入行的读取。

**64×64：8×8 分块、4×4 子块交换。** 64 个 int 的行跨度为 256 字节，相隔四行便跨过整个 1 KiB 缓存。简单 8×8 转置容易在 B 的上下半块之间反复冲突。实现先处理 A 的上四行，将右上子块临时存入 B 的空闲位置；然后读取暂存值、装入 A 的左下子块并交换到最终位置；最后转置右下子块。暂存值在覆盖前已读取到局部变量，不需要额外数组。

**一般尺寸：16×16 分块及边界判断。** 对 61×67 等非整块尺寸，在循环中同时检查矩阵边界和块边界，保证每个元素被正确转置且无越界。按尺寸选择分块策略仅依赖矩阵布局，未硬编码矩阵内容或测试答案。

### 3.3 性能结果

| M×N | 基线 miss | 优化 miss | miss 减少 | 满分上限 | 得分 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 32×32 | 1184 | 288 | 75.68% | 300 | 12/12 |
| 64×64 | 4724 | 1228 | 74.01% | 1300 | 12/12 |
| 61×67 | 4424 | 1993 | 54.95% | 2000 | 16/16 |

三组测试均报告 `correctness=1`。61×67 的结果接近满分阈值，复现时应保持课程的编译参数与测试环境。算法总时间复杂度为 O(MN)，辅助空间为 O(1)。

实际运行输出（摘录各函数统计及正确性结果）：

```text
$ ./test-trans -M 32 -N 32
func 0 (Transpose submission): hits:1765, misses:288, evictions:256
func 1 (Simple row-wise scan transpose): hits:869, misses:1184, evictions:1152
Summary for official submission (func 0): correctness=1 misses=288
TEST_TRANS_RESULTS=1:288
```

```text
$ ./test-trans -M 64 -N 64
func 0 (Transpose submission): hits:9017, misses:1228, evictions:1196
func 1 (Simple row-wise scan transpose): hits:3473, misses:4724, evictions:4692
Summary for official submission (func 0): correctness=1 misses=1228
TEST_TRANS_RESULTS=1:1228
```

```text
$ ./test-trans -M 61 -N 67
func 0 (Transpose submission): hits:6186, misses:1993, evictions:1961
func 1 (Simple row-wise scan transpose): hits:3755, misses:4424, evictions:4392
Summary for official submission (func 0): correctness=1 misses=1993
TEST_TRANS_RESULTS=1:1993
```

## 4. Part C：矩阵乘法

### 4.1 优化思路

基线 i-j-k 循环计算单个输出元素时按列访问 B，连续访问之间相差一行，造成大量缺失。本实现以 2×8 的输出块为单位，同时累加两行、八列共 16 个输出值。

对每个 k，读入 `A[i][k]` 和 `A[i+1][k]`，遍历 B 第 k 行的 8 个连续元素。每个 B 元素用于两个输出行，而每个 A 元素用于八个输出列。中间和保存在局部标量中，完成整个 k 循环后才一次写入 C，避免反复读写部分和。

局部变量在 `-O0` 下可能位于栈上，并不保证全在硬件寄存器中。课程性能统计过滤栈地址，因此这里的 miss 优化应理解为课程统计模型下对矩阵访问的优化。

剩余不足八列的部分使用双行点积，剩余单行使用普通点积，支持任意正尺寸。所有输出均从零累加后赋值，不依赖 C 的初始内容，也不修改 A、B。时间复杂度仍为 O(N²M)，辅助空间为 O(1)。

### 4.2 结果

32×32 测试中，基线 miss=35908，优化后 miss=2612，减少约 92.73%；`correctness=1`，低于满分上限 3999，获得 25/25。

转置和乘法还分别验证了 `(M,N)=(1,1),(7,9),(16,17),(32,32),(64,64),(61,67),(8,2),(3,5)`，共 16 个正确性用例全部通过，覆盖奇数尺寸、尾块和单元素情况。记录见 `results/correctness.txt`。

实际运行输出：

```text
$ ./test-mul -M 32 -N 32
Function 0 (2 total)
Step 1: Validating and generating memory traces
Step 2: Evaluating performance (s=5, E=1, b=5)
func 0 (Multiply submission): hits:35281, misses:2612, evictions:2580

Function 1 (2 total)
Step 1: Validating and generating memory traces
Step 2: Evaluating performance (s=5, E=1, b=5)
func 1 (Simple i-j-k multiply): hits:30657, misses:35908, evictions:35876

Summary for official submission (func 0): correctness=1 misses=2612

TEST_MUL_RESULTS=1:2612
```

## 5. Bonus：黑盒缓存探测

实现只调用 `cache_load`、`cache_store`、`cache_flush` 和 `report`，根据接口规定的参数范围进行探测，不读取评分器内部状态，不依赖学号或缓存答案。

### 5.1 块大小 b

清空缓存并读取地址 0，再依次访问偏移 1、2、4、8 等。第一个不命中的 2 的幂对应块大小 2^b。

### 5.2 相联度 E 与组索引位数 s

由于接口规定 s≤9，取地址步长 `2^(b+9)`，所有探测块必定落入同一组。从候选 E=1 开始装入 E+1 个不同块，重新检查这些块是否仍驻留。首次发现被淘汰时，即确定相联度。

确定 E 后逐步尝试 `2^(b+s)` 的步长。步长较小时，E+1 个块分散到多个组，不会使单组过满；首次发生淘汰的步长对应真实 s。

每个候选目标的检查均重新清空并装入缓存，避免一次检查的 miss 改变下一次检查所依赖的缓存状态。RANDOM 策略可能在独立实验中保留被检查的目标，因此最多重复 24 轮以降低漏判概率。这是统计探测，不构成针对任意随机序列的绝对正确性保证。

### 5.3 写分配与替换策略

清空缓存后对地址 0 执行 store，再执行 load：若 load 命中则采用写分配，否则不采用写分配。

在同一组装入 E 个块，重新访问第 0 个块，再插入一个新块。LRU 应淘汰第 1 个块，FIFO 应淘汰第 0 个块。分别在独立实验中检查各块，变换地址重复 32 轮；始终符合某一模式则报告对应策略，两者均不符合则报告 RANDOM。E=1 时替换策略不参与评分。

### 5.4 验证结果

以学号 24300200009 运行课程测试，几何参数正确 8/8，写分配正确 8/8，需要区分替换策略的配置正确 6/6，获得 10/10。静态检查也通过。

额外对 E∈{1,2,3,4,5,6,8,12,16} 与三种策略的组合进行 27 组测试，全部通过。额外测试不代表穷举了全部 b、s 和随机序列。

实际运行输出（来自完整评分中的 Bonus 测试）：

```text
$ ./test-solver -q -i 24300200009
Step 1: Checking solver.o and solver.c
Step 2: Running ./solver on the practice caches of 24300200009

slot cache                            answer                             probes  result
0    b=6 s=4 E=2  LRU    wa=1         b=6 s=4 E=2  LRU    wa=1             1650  ok
1    b=7 s=2 E=5  LRU    wa=0         b=7 s=2 E=5  LRU    wa=0             5023  ok
2    b=4 s=4 E=2  FIFO   wa=0         b=4 s=4 E=2  FIFO   wa=0             1648  ok
3    b=6 s=3 E=8  FIFO   wa=1         b=6 s=3 E=8  FIFO   wa=1            15198  ok
4    b=5 s=4 E=16 RANDOM wa=1         b=5 s=4 E=16 RANDOM wa=1            79151  ok
5    b=7 s=9 E=2  RANDOM wa=0         b=7 s=9 E=2  RANDOM wa=0             3091  ok
6    b=5 s=9 E=1  -      wa=0         b=5 s=9 E=1  -      wa=0             1317  ok
7    b=4 s=7 E=1  -      wa=1         b=4 s=7 E=1  -      wa=1             1028  ok

Geometry (b, s, E) right: 8/8
Write-allocate right (with geometry): 8/8
Policy right (with geometry, E > 1): 6/6
```

## 6. 总体测试结果

| 项目 | 实际得分 | 满分 |
| --- | ---: | ---: |
| Part A | 35 | 35 |
| Part B | 40 | 40 |
| Part C | 25 | 25 |
| Bonus | 10 | 10 |
| 合计 | 110 | 110 |

本次评分器实际输出 `Total points 110.000 110`。此为当前提供的自动测试结果；报告评分及其他未提供的检查由课程决定。

完整重新编译输出（`make -B` 强制重建全部目标，退出码为 0）：

```text
$ make -B
gcc -g -Wall -Werror -fsigned-char -o csim csim.c cachelab.c -lm
gcc -g -Wall -Werror -fsigned-char -o test-csim test-csim.c
gcc -g -Wall -Werror -fsigned-char -O0 -c trans.c
gcc -g -Wall -Werror -fsigned-char -o test-trans test-trans.c perf.c cachelab.c trans.o
gcc -g -Wall -Werror -fsigned-char -O0 -o tracegen tracegen.c trans.o cachelab.c
gcc -g -Wall -Werror -fsigned-char -O0 -c mul.c
gcc -g -Wall -Werror -fsigned-char -o test-mul test-mul.c perf.c cachelab.c mul.o
gcc -g -Wall -Werror -fsigned-char -O0 -o tracegen-mul tracegen-mul.c mul.o cachelab.c
gcc -g -Wall -Werror -fsigned-char -O2 -fno-stack-protector -c solver.c
gcc -g -Wall -Werror -fsigned-char -O2 -fno-stack-protector -o solver solver.o libsolve.c
```

总评分输出（节选）：

```text
$ python3 driver.py -i 24300200009
Cache Lab summary:
                        Points   Max pts      Misses
Csim correctness        35.000        35            
Trans perf 32x32        12.000        12         288
Trans perf 64x64        12.000        12        1228
Trans perf 61x67        16.000        16        1993
Mul perf 32x32          25.000        25        2612
Reverse-engineering     10.000        10            
          Total points 110.000       110
```

## 7. 复现命令与原始记录

在已安装 gcc、make、python3、valgrind 的 x86_64 Linux 中运行：

```bash
make clean && make
./test-csim
./test-trans -M 32 -N 32
./test-trans -M 64 -N 64
./test-trans -M 61 -N 67
./test-mul -M 32 -N 32
./test-solver -i 24300200009
python3 driver.py -i 24300200009
```

原始记录：

| 文件 | 内容 |
| --- | --- |
| `results/build.txt` | 全部目标重新编译记录 |
| `results/csim.txt` | 模拟器评分与边界测试 |
| `results/trans-32.txt`、`results/trans-64.txt`、`results/trans-61-67.txt` | 三组转置完整输出 |
| `results/mul-32.txt` | 乘法优化与基线输出 |
| `results/summary.txt` | 包含本学号 Bonus 的完整评分记录 |
| `results/correctness.txt` | 16 组矩阵正确性检查 |
| `results/csim-extra.txt` | 随机轨迹对比检查 |
| `results/bonus-extra.txt` | 27 组额外缓存探测检查 |

导出 PDF 后，将四份源代码和 PDF 放在仓库根目录，按 README 提交。
