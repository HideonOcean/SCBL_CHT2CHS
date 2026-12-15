# SC6Guard.asi —— 游戏 / FusionFix 的日志与崩溃转储

参考兄弟项目 SCSC 的 `SC1Subtitle.asi`，**单个 ASI**，由 Ultimate ASI Loader
加载（导出 `InitializeASI`），不修改 FusionFix、不 hook 游戏代码。

> 原名 `SCBLGuard.asi`，第三十二轮起产物更名为 **`SC6Guard.asi`**
> （6 即《Splinter Cell: Blacklist》第 6 代，`SC6` 是游戏内部代号前缀，
> 免责声明视频即 `SC6_Disclaimer.bik`）。

## 组成

| 文件 | 作用 |
| --- | --- |
| `SC6Guard.asi` | 唯一必需文件（158,720 B，x86，静态 CRT） |
| `SC6Guard.ini` | **可选**：`log=1`、`dmp=1`、`expect_sha256=...`；缺失时用默认值 |
| `host.exe` | 仅开发冒烟用，不随发布包分发 |

## 安装

把 `SC6Guard.asi` 放到 `src\SYSTEM\scripts\`（与 FusionFix 的 ASI 同目录）即可。
不需要额外的 exe 或配置文件。

首次加载后生成（转储目录 = ASI 所在目录下的 `dump`）：

```
scripts\dump\
  SC6Guard.log                  启动、环境、FusionFix 哈希/版本、模块
  crash_YYYYMMDD_HHMMSS.txt     异常码/地址/寄存器/模块列表 + hits.log 尾部
  crash_YYYYMMDD_HHMMSS.dmp     MiniDump（0x1 = Normal|WithDataSegs）
```

## 转储实现（单 ASI 的关键）

在异常过滤器里直接把栈上的 `EXCEPTION_POINTERS` 交给 `MiniDumpWriteDump`
会返回 `ERROR_PARTIAL_COPY`（0x8007012B），dmp 为 0 字节。

修复：先把 `EXCEPTION_RECORD` 与 `CONTEXT` 复制到静态区，构造新的
`EXCEPTION_POINTERS` / `MINIDUMP_EXCEPTION_INFORMATION` 再传入。
实测单 ASI 可直接生成 380 KB 左右的 dmp，**不再需要外部转储助手**。

- `SetUnhandledExceptionFilter` 链式接管：先写自己的转储，再把异常交还上一个；
- dbghelp 在 `InitializeASI`（正常上下文）里加载；
- busy 标志 + `__try/__except` 防递归；
- 启动日志会尝试读取 `update\Localization\Subtitles\hits.log` 的尾部写入崩溃报告。

## 可选配置（SC6Guard.ini）

```ini
log=1          ; 0 关闭日志
dmp=1          ; 0 关闭崩溃转储
; expect_sha256=<FusionFix ASI 的 SHA-256>，不匹配时日志告警
```

## 冒烟结果

| 用例 | 结果 |
| --- | --- |
| 仅 `SC6Guard.asi`（无 ini/exe）`host.exe SC6Guard.asi` | `InitializeASI ok`，日志正常 |
| 同上 `--crash` | `crash_*.txt` 803 B + `crash_*.dmp` 377,630 B（`minidump=ok`） |

## 编译

```powershell
guard\src\build.bat
```

MSVC x86，`/MT /O2 /utf-8`；产物 `SC6Guard.asi`（另编 `host.exe` 用于冒烟）。
编译后把 `SC6Guard.asi` 复制到 `guard\bin\`，并更新 `SHA256SUMS.txt`。

当前二进制：`guard/bin/SC6Guard.asi`，158,720 B，
SHA-256 `c6dd8c73373d649835659019c3e37b3d308af23b67f1614b1d96bab86523cd31`。
