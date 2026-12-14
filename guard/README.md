# SCBLGuard.asi —— 游戏 / FusionFix 的日志与崩溃转储

参考兄弟项目 SCSC 的 `SC1Subtitle.asi` 实现，独立 ASI，由 Ultimate ASI Loader 加载
（导出 `InitializeASI`），**不修改 FusionFix 源码、不 hook 游戏代码**。

## 组成

| 文件 | 作用 |
| --- | --- |
| `bin/SCBLGuard.asi` | 主插件（158,208 B，x86，静态 CRT） |
| `bin/SCBLDump.exe` | 独立转储助手（在异常上下文外调用 dbghelp） |
| `bin/host.exe` | 冒烟宿主：`LoadLibrary` + `InitializeASI`，可选 `--crash` |
| `src/` | 源码与 `build.bat`、默认 `SCBLGuard.ini` |

## 安装

把 `SCBLGuard.asi`、`SCBLDump.exe`、`SCBLGuard.ini` 放到
`src\SYSTEM\scripts\`（与 `SplinterCellBlacklist.FusionFix.asi` 同目录）。

首次加载后生成：

```
scripts\SCBLGuard\dump\
  SCBLGuard.log                 启动、环境、FusionFix 哈希/版本、模块
  crash_YYYYMMDD_HHMMSS.txt     异常码/地址/寄存器/模块列表 + hits.log 尾部
  crash_YYYYMMDD_HHMMSS.dmp     MiniDump（0x1 = Normal|WithDataSegs）
```

## 配置（SCBLGuard.ini）

```ini
log=1          ; 0 关闭日志
dmp=1          ; 0 关闭崩溃转储
; expect_sha256=<FusionFix ASI 的 SHA-256>，不匹配时日志告警
```

## 行为

- `SetUnhandledExceptionFilter` 链式接管：先写自己的转储，再把异常交还上一个处理器；
- dbghelp 在 `InitializeASI`（正常上下文）里加载；
- 崩溃时由 `SCBLDump.exe` 在独立进程里写 dmp，避免异常上下文导致
  `ERROR_PARTIAL_COPY`（实测 in-process 会失败，外部助手成功）；
- busy 标志 + `__try/__except` 防递归；
- 启动日志会尝试读取 `update\data\Localization\Maps\hits.log` 的尾部写入崩溃报告。

## 冒烟结果

| 用例 | 结果 |
| --- | --- |
| `host.exe SCBLGuard.asi` | `InitializeASI ok`，日志 6 行，`minidump=yes` |
| `host.exe SCBLGuard.asi --crash` | `crash_*.txt` 782 B + `crash_*.dmp` 337,292 B |

## 编译

```powershell
tool\SCBLGuard\build.bat
```

MSVC x86，`/MT /O2 /utf-8`；产物 `SCBLGuard.asi`、`SCBLDump.exe`、`host.exe`。
