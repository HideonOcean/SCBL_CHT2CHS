# FusionFix：官方版本备份 + 按关卡松散字幕补丁

本目录保存两样东西：

1. `release/SplinterCellBlacklist.FusionFix.zip`
   官方 release 原包备份（8,266,614 B，
   SHA-256 `e7ab5a39f4861e90f1ea56c6f63321823f4d20b154977f563af3a4e34f5feb44`）；
2. `patched/`
   基于**该 release 对应的源码提交** `9807c6bc83e46c84ed1e0afebf0a6473fecefe15`
   重新编译的 FusionFix，只新增“按关卡松散字幕”功能。

## 补丁做什么

严格路径：

```
<游戏>\src\SYSTEM\update\data\Localization\Maps\<UMD 名>\tempmapcht.xml
<游戏>\src\SYSTEM\update\data\Localization\Maps\<UMD 名>\tempconversationcht.xml
```

- 只有 **归档名 + 条目名 + 文件存在** 三者同时命中才替换；
- 任一不满足返回空，完全保持原加载逻辑；
- 只处理 `tempmapcht.xml` / `tempconversationcht.xml`，不碰其他语言与文件；
- 命中记录到 `update\data\Localization\Maps\hits.log`。

> 注意：Windows 的 NTFS 大小写不敏感，`update\Data`（FusionFix 自带）
> 与 `update\data`（本补丁的 Maps）会合并为同一目录；
> 在大小写敏感环境（Wine/ext4）下需要保留两份目录。

## 目录

| 文件 | 说明 |
| --- | --- |
| `release/SplinterCellBlacklist.FusionFix.zip` | 官方 release 备份（MIT） |
| `patched/SplinterCellBlacklist.FusionFix.asi` | 补丁版 ASI，1,483,264 B |
| `patched/LooseMaps.hpp` | 新增的路径解析（严格命中） |
| `patched/FileManager.patch` | 相对 `9807c6b` 的完整补丁（198 行） |
| `patched/SplinterCellBlacklist.FusionFix.vcxproj` | 生成的 VS2026 工程（参考） |
| `patched/BUILD.md` | 编译步骤、子模块、验收 |
| `LICENSE-MIT.txt` | 上游许可证 |

## 版本对应关系

- 官方 release 资产更新于 2026-10-04 15:41，ASI PE 时间戳 15:39:58；
- 最接近的源码提交为 `9807c6b`（2026-10-04 15:35:56）；
- 官方 ASI 5,195,600 B 中有 3,784,016 B 是 zlib 压缩的 PDB
  （解压 16.8 MB），本目录的 ASI 不含 PDB，所以只有 1.48 MB；
- 与官方相比，`.text` 586,474 → 643,286（补丁 + 编译器差异）。
