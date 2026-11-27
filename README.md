# uFMOD 1.25.2a — x64 汇编移植

把原版 32 位 uFMOD（WinMM / DirectSound / OpenAL，全部 XM 效果）移植到 x64：

- **Windows x64**：MASM64（ML64）、NASM、FASM，驱动为 WinMM / DirectSound / OpenAL。
- **Linux x86-64**：NASM、FASM（ELF64，System V ABI），驱动为 OSS / ALSA / OpenAL。

原有的 `ufmodlib/` 32 位源码保持原样，本目录是独立的 x64 版本。

## 产物

| 文件 | 说明 |
| --- | --- |
| `ufmod64.dll` | WinMM 驱动，导出 `uFMOD_*` |
| `dsufmod64.dll` | DirectSound 驱动，导出 `uFMOD_DSPlaySong` + 通用 `uFMOD_*` |
| `oalufmod64.dll` | OpenAL 驱动，导出 `uFMOD_OALPlaySong` + 通用 `uFMOD_*` |
| `ufmod64.lib` / `dsufmod64.lib` / `oalufmod64.lib` | 对应的 x64 导入库（链接 DLL 用） |
| `*_static.lib` | **静态库**（包含代码，可直接链入 EXE） |
| `dist/linux/` | Linux x64 的 NASM/FASM 对象、静态库与测试程序 |
| `src/` | 完整 x64 汇编源码 |
| `test/` | 测试宿主、通用播放器源码与已编译的 EXE |

导出表与原 32 位 DLL 一致（每个 DLL 9 个导出）：

```
WinMM:        uFMOD_PlaySong, uFMOD_Jump2Pattern, uFMOD_Pause, uFMOD_Resume,
              uFMOD_GetTime, uFMOD_GetStats, uFMOD_GetRowOrder, uFMOD_GetTitle,
              uFMOD_SetVolume
DirectSound:  uFMOD_DSPlaySong + 上面除 PlaySong 外的 8 个通用导出
OpenAL:       uFMOD_OALPlaySong + 上面除 PlaySong 外的 8 个通用导出
```

## 构建

依赖：Visual Studio 2022（`ml64.exe`、`link.exe`）、Windows 10 SDK 的 x64 导入库。

```bat
build.bat          :: MASM 版本：生成 DLL、导入库和静态库
build_nasm.bat     :: NASM 版本：输出到 dist\nasm（需要 nasm.exe，见下）
build_fasm.bat     :: FASM 版本：输出到 dist\fasm（需要 FASM，见下）
build_linux.sh     :: Linux x64（在 WSL/Linux 中运行）：NASM/FASM 的 OSS/ALSA/OpenAL
run_tests_linux.sh :: Linux 测试（ALSA null / OpenAL null，OSS 自动跳过）
build_tests.bat    :: 生成 test\*.exe（需要 cl.exe、rc.exe）
run_tests.bat      :: 跑一遍 MASM 版本功能测试（会实际播放 mini.xm）
run_tests_nasm.bat :: 跑一遍 NASM 版本功能测试
run_tests_fasm.bat :: 跑一遍 FASM 版本功能测试
```

### NASM 构建

`build_nasm.bat` 用 NASM（`-f win64`）生成 COFF 对象，再用 `link.exe` 链接，
产物在 `dist\nasm\`：

```
dist\nasm\ufmod64.dll / dsufmod64.dll / oalufmod64.dll
dist\nasm\*.lib         导入库 + 静态库
dist\nasm\*.obj         原始 NASM COFF 对象
```

NASM 不在 PATH 时，用环境变量指定：

```bat
set UF_NASM=C:\path\to\nasm.exe
build_nasm.bat
run_tests_nasm.bat
```

NASM 版的公共源码由 `tools\masm2nasm.py` 从 MASM 源自动转换
（`IF/ENDIF` → `%if/%endif`、`PUBLIC` → `global`、去掉 `PTR`、`st(0)` → `st0`），
生成结果已提交在 `src\nasm\`，因此没有 Python 也能构建。修改 `src\*.inc` /
`ufmod64.asm` 后，建议运行一次：

```bat
python tools\masm2nasm.py --out src\nasm\core64_nasm.inc src\core_mixer64.inc src\core_loader64.inc src\core_note64.inc src\core_eff64.inc
python tools\masm2nasm.py --out src\nasm\ufmod64_nasm.inc src\ufmod64.asm
```

本项目用 NASM 2.16.03 验证。

### FASM 构建

```bat
set UF_FASM=C:\path\to\FASM.EXE
build_fasm.bat
run_tests_fasm.bat
```

产物在 `dist\fasm\`（DLL、导入库、静态库、原始 COFF 对象）。FASM 版公共源码由
`tools\masm2nasm.py --dialect fasm` 生成，已提交在 `src\fasm\`：

- `IF/ENDIF` → `if/end if`、`PUBLIC` → `public`
- 去掉 `PTR`、`st(0)` → `st0`
- `lea reg, symbol` → `lea reg, [symbol]`（FASM 的 LEA 必须带方括号）

已验证 FASM 1.73.35。注意 FASM 会处理 `if/else` **两个分支**里的同名 `EQU`
（后定义者胜出），因此 `DoFlags` 的 `flags_sptr`/`flags_iptr` 用了单一表达式
`16 + 8*INSTRUMENTVIBRATO_ON`，而不是 if/else 定义。

> **中文路径说明**：`ml64.exe` 在某些系统上无法打开非 ASCII 路径。`build.bat`
> 会自动把源码复制到 `%TEMP%\ufmod-x64-build`（ASCII 路径）里汇编/链接，再把
> 产物拷回本目录。测试程序同理使用 `%TEMP%\ufmod-x64-tests`。

脚本会自动通过 `vswhere.exe` 定位 Visual Studio，并通过注册表
`HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots` 定位 Windows SDK；
即使 VS/SDK 不在默认盘符（本机在 `H:`）也能工作。

## Linux x64

Linux 版使用 ELF64 对象 + System V ABI，公共混音核心与 Windows 版相同，
平台层在 `src/linux/`。驱动按原版 Linux uFMOD 的做法提供 **OSS / ALSA / OpenAL**
三种变体。

### 构建（在 WSL 或原生 Linux 中）

依赖：

```sh
sudo apt install nasm gcc binutils libasound2-dev libopenal-dev
# 可选：FASM（sudo apt install fasm，或把 Linux 版 fasm 放进 PATH / 设置 FASM=...）
```

```sh
bash build_linux.sh
bash run_tests_linux.sh [song.xm] [seconds]
```

产物：

```
dist/linux/nasm/   oss.o alsa.o oal.o
                   libufmod_oss.a libufmod_alsa.a libufmod_oal.a
                   play_alsa_nasm play_oal_nasm play_oss_nasm
dist/linux/fasm/   同上（*_fasm）
```

测试默认用 ALSA 的 `null` PCM 和 OpenAL Soft 的 null 后端；OSS 需要 `/dev/dsp`
（WSL 没有，脚本会自动跳过运行，但对象/静态库仍会构建）。构建目录默认是
`/tmp/ufmod-linux-build`，可用 `UFMOD_LINUX_BUILD` / `UFMOD_LINUX_DIST` 覆盖。

### 链接

```sh
# ALSA
gcc -no-pie myplayer.c libufmod_alsa.a -lasound -lpthread -lm
# OpenAL
gcc -no-pie myplayer.c libufmod_oal.a -lopenal -lpthread -lm
# OSS
gcc -no-pie myplayer.c libufmod_oss.a -lpthread
```

`-no-pie` 是必须的：混音器的效果跳转表使用 64 位绝对地址（与 Windows 对象同理）。

### API

```c
/* OSS */
int uFMOD_PlaySong(void *lpXM, void *param, int fdwSong);
/* ALSA：第 4 个参数是 PCM 设备名，如 "default"、"hw:0,0"；测试用 "null" */
int uFMOD_ALSAPlaySong(void *lpXM, void *param, int fdwSong, const char *pszPCM_dev);
/* OpenAL：第 4 个参数是调用方创建的 source 名 */
int uFMOD_OALPlaySong(void *lpXM, void *param, int fdwSong, unsigned source);
```

其余 `uFMOD_Jump2Pattern` / `Pause` / `Resume` / `GetTime` / `GetStats` /
`GetRowOrder` / `GetTitle` / `SetVolume` 与原版一致。`PlaySong` **成功返回非零，
失败返回 0**；停止用 `uFMOD_*PlaySong(0, 0, 0[, 0])`。

Linux 版只支持 `XM_MEMORY` / `XM_FILE`（不含 Windows 资源加载），
字符串为 ANSI，混音率 48000 Hz。

### 实现说明

- 平台层用系统调用完成文件 I/O（open/read/lseek/close）和内存分配
  （mmap 的小型堆）；不依赖 libc 的文件/堆 API。
- 混音线程用 **pthread**（`pthread_create`/`pthread_join`）而不是原版 32 位
  Linux 的 `clone()`。原版用 clone 避免 libc 依赖；x64 版已经链接 ALSA/OpenAL
  （它们本身依赖 libc/pthread），使用 pthread 可以让混音线程拥有正确的 TLS，
  OpenAL 的 “current context” 才能在新线程中生效。
- OpenAL：`PlaySong` 记住调用方当前的 context，混音线程启动时
  `alcMakeContextCurrent` 恢复它；Windows 版不需要这一步（线程模型不同）。
- ALSA：线程优先用 `snd_pcm_avail_update` 判断可用块；若设备报告 0（例如
  `null` 插件不推进时钟），仍尝试一次 `snd_pcm_writei`，由 writei 的阻塞行为
  在真实设备上提供正确的节拍。`null` 下测试会明显快于实时，这是预期现象。
- 原版 Linux 的 `clone` 线程栈/`thread_top` 已不再使用；不再需要 64 KB 静态栈。

### Linux 已验证

- NASM 与 FASM 的 OSS/ALSA/OpenAL 三种对象都成功汇编、链接
- ALSA（`null` 设备）与 OpenAL（OpenAL Soft null 后端）实际混音：
  `GetTitle`/`GetTime`/`GetStats`/`GetRowOrder` 正常变化
- `Pause`/`Resume` 期间 `GetTime` 冻结/恢复
- 停止后再次 `PlaySong`（replay）正常，堆和线程重建
- OSS 因 WSL 无 `/dev/dsp` 只验证构建/链接

## C 调用示例

x64 下没有 stdcall/cdecl 的区别，函数声明不需要 `__stdcall`：

```c
/* WINMM */
void *uFMOD_PlaySong(void *lpXM, void *param, int fdwSong);
void  uFMOD_Jump2Pattern(unsigned pat);
void  uFMOD_Pause(void);
void  uFMOD_Resume(void);
unsigned uFMOD_GetTime(void);
unsigned uFMOD_GetStats(void);
unsigned uFMOD_GetRowOrder(void);
char *uFMOD_GetTitle(void);
void  uFMOD_SetVolume(unsigned vol);

/* DirectSound */
int   uFMOD_DSPlaySong(void *lpXM, void *param, int fdwSong, void *lpDSBuffer);

/* OpenAL */
int   uFMOD_OALPlaySong(void *lpXM, void *param, int fdwSong, unsigned source);
```

`fdwSong` 取值与原版相同：`XM_RESOURCE=0`、`XM_MEMORY=1`、`XM_FILE=2`、
`XM_NOLOOP=8`、`XM_SUSPENDED=16`。DirectSound 版本要求调用方传入一个已按
16-bit 立体声/48 kHz 初始化的 `IDirectSoundBuffer`（缓冲区长 65536 字节）。
OpenAL 版本要求调用方在有效的 OpenAL context 中创建一个 source 并把它的
名字（`ALuint`）传进来；uFMOD 会自己生成/回收 16 个 AL buffer。`oalufmod64.dll`
静态导入 `openal32.dll`（OpenAL Soft 或 Creative 的实现均可），因此运行前需
保证 64 位 `openal32.dll` 可见。

## 通用播放器

`build_tests.bat` 会生成 4 个可直接运行的播放器：

| EXE | 驱动 | 链接方式 |
| --- | --- | --- |
| `test\ufmodplay.exe` | WinMM / DirectSound（`--ds`） | 运行时加载 DLL |
| `test\ufmodplay_static.exe` | WinMM | 静态链接 `ufmod64_static.lib` |
| `test\ufmodplay_static_ds.exe` | DirectSound | 静态链接 `dsufmod64_static.lib` |

用法：

```bat
ufmodplay <file.xm> [--ds] [--noloop] [--seconds N] [--volume N] [--dll path]
```

- 可以直接把 XM 文件拖到 EXE 上（路径作为第一个参数）。
- 播放中：**空格** 暂停/继续，**+ / -** 调节音量，**Q / Esc** 退出。
- `--seconds N` 播放 N 秒后自动退出（方便脚本测试；0 = 一直播放到按键）。
- `--noloop` 只播一遍；默认循环。
- 动态播放器按 “EXE 所在目录 → 上级目录 → 系统 DLL 搜索路径” 查找
  `ufmod64.dll` / `dsufmod64.dll`，也可用 `--dll` 显式指定。
- 静态播放器不需要任何 uFMOD DLL。

## 静态库

`build.bat` 同时生成：

- `ufmod64_static.lib` — WinMM 静态库（含完整汇编代码）
- `dsufmod64_static.lib` — DirectSound 静态库（含完整汇编代码）
- `ufmod64.lib` / `dsufmod64.lib` — 仅供链接 DLL 的导入库

静态链接示例：

```bat
cl myplayer.c ufmod64_static.lib winmm.lib

:: DirectSound 静态版还需要 dsound/ole32/user32
cl myplayer.c dsufmod64_static.lib dsound.lib ole32.lib user32.lib
```

注意：

- 不要同时链接 `ufmod64_static.lib` 和 `dsufmod64_static.lib`，两者都定义了
  `uFMOD_Jump2Pattern` 等通用符号；按驱动二选一。
- 静态库对象里的 `DllEntry` 不会被 EXE 引用，链接器会丢弃，不影响 EXE 入口。
- 静态链接的 `ufmodplay_static.exe` 依赖只有 `KERNEL32.dll`、`WINMM.dll`，
  不依赖 `ufmod64.dll`（可用 `dumpbin /dependents` 验证）。

## 已验证

用 `Examples/EBASIC/mini.xm`（2 声道、13 pattern、32 order）验证：

- WinMM：文件、内存、RCDATA 资源三种加载方式均可播放
- DirectSound：创建 48 kHz/16-bit 立体声次缓冲后正常播放
- OpenAL：传入调用方创建的 source 后正常播放（OpenAL Soft 的 null 后端验证）
- `GetTitle` / `GetTime` / `GetStats` / `GetRowOrder` 数值正常变化
- `Pause`/`Resume`：暂停期间 `GetTime` 冻结
- `Jump2Pattern` 跳转正常
- 同进程停止后再次 `PlaySong` 正常（堆/线程重建）
- `XM_NOLOOP`：播放到最后一序后停止输出，线程退出
- 连续 8 秒播放无崩溃
- 4 个播放器（动态 WinMM / 动态 DirectSound / 静态 WinMM / 静态 DirectSound）
  均可播放任意路径的 XM（含带空格的路径）
- 静态链接的播放器不依赖任何 uFMOD DLL

## 实现要点（维护者参考）

- **指针宽度**：所有结构体中的 4 字节指针改成 8 字节，`equs64.inc` 重新推导偏移。
- **保持与 XM 文件布局兼容**：
  - `uF_MOD` 的 0..335 字节仍与 XM 头完全一致（`LoadXM` 直接把 336 字节头读进
    `_mod`），4 个运行时指针字段移到 336..367。
  - `uF_SAMP` 前 20 字节仍对应样本头，`buff` 指针移到偏移 24。
  - `uF_INST` 的 16 个样本指针占 128 字节，其后的 208 字节仍与文件里的
    keymap + 包络块逐字节对应。
- **x64 calling convention**：所有 Win32 调用按 `RCX/RDX/R8/R9` + 32 字节
  shadow space + 16 字节栈对齐重写；内部函数保留原版的寄存器/栈约定，但修正了
  对齐。
- **跳转表**：`S1_TBL`/`S2_TBL`/`S3_TBL`/`S4_TBL` 改为 8 字节表项（`dq`），
  用 `R10`/`R11` 取表地址，避免破坏 `ECX`（S1_C21 需要 `ECX=iptr`）。
- **DoNote 的 EBX 副作用**：原版 `DoNote` 返回时 `EBX` 指向当前 pattern
  （`SW_Fill` 用 `cmp ax,[ebx]` 比较行数）。移植版显式保留了这个行为。
- **x64 特有的负偏移问题**：`Envelope` 里 `add ebx,-12` 在 32 位下是地址回绕，
  在 x64 下会零扩展成 `0x00000000FFFFFFF4`，与 64 位指针相加会多出
  `0x100000000`。已改为 64 位 `add rbx,-12`。
- **DirectSound vtable**：x64 表项 8 字节，原 32 位偏移需翻倍
  （`GetCurrentPosition=32, Lock=88, Play=96, SetCurrentPosition=104, Stop=144,
  Unlock=152, Restore=160`）。
- **文件缓存**：`file_open` 把 cache offset 初始化为 1，强制第一次读走
  “填充 8 KB 缓存”路径（与原版一致）。

## 已知差异 / 限制

- 当前只配置了 **48000 Hz、ANSI 字符串、STRONG 音量斜坡**；原版的
  22050/44100 Hz、Unicode 构建尚未接线（改 `masm64.asm` 顶部常量即可）。
- Linux 版混音线程用 pthread（原版 32 位 Linux 用 clone），原因见 Linux 章节。
- Linux 版不支持资源加载（`XM_RESOURCE`），只支持 `XM_MEMORY` / `XM_FILE`。
- Linux 版 `PlaySong` 成功返回非零、失败返回 0。
- PBASIC / EBASIC / VB6 / BlitzMax 等非 C 包装未移植；只提供 C ABI 的 DLL/对象。
- DirectSound 的 `uFMOD_DSPlaySong` 成功时返回 **1**（文档要求“正数”）。
  32 位原版返回 `&hWaveOut` 指针，但在 x64 下指针低 32 位可能为负，不能作为
  `int` 返回值使用。失败仍返回 `-1`。
- WinMM 的 `uFMOD_PlaySong` 成功时返回 `&hWaveOut`（与原文档一致）。
- `XM_NOLOOP` 结束时会直接停止输出设备（`waveOutReset` / DS `Stop`），随后
  混音线程退出；堆等资源仍由之后的 `uFMOD_PlaySong(0,0,0)` 或 `DllMain`
  的 `PROCESS_DETACH` 释放。
- 资源加载（`XM_RESOURCE`）和 ADPCM 样本路径已经移植，但只用 `mini.xm`
  做了基本验证；建议再用更多曲目（尤其是 ADPCM、包络、多层 pattern）回归。
- 原 `ufmodlib/` 未做任何修改。

## 版权

移植自 uFMOD 1.25.2a 公开源码，原版权归 Asterix 和 Quantum（2005–2008）所有。
本 x64 移植保持同样的“as-is”许可。
