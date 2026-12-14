# 编译：FusionFix + 按关卡松散字幕（基线 9807c6b）

## 1. 基线

- 仓库：https://github.com/ThirteenAG/WidescreenFixesPack
- 提交：`9807c6bc83e46c84ed1e0afebf0a6473fecefe15`
  （官方 release `SplinterCellBlacklist.FusionFix.zip`，
  SHA-256 `e7ab5a39…feb44` 的构建来源）
- 许可证：MIT

## 2. 本机环境（已实测）

| 项 | 值 |
| --- | --- |
| Visual Studio | Community 2026 18.2（`D:\Software\Microsoft Visual Studio`） |
| MSVC | 14.50.35717（v145） |
| Windows SDK | 10.0.26100 / 10.0.22621 |
| Premake | 仓库自带 `premake5.exe`（支持 `vs2026`） |

## 3. 获取源码与子模块

```powershell
git init WFP && cd WFP
git remote add origin https://github.com/ThirteenAG/WidescreenFixesPack.git
git fetch --depth 1 origin 9807c6bc83e46c84ed1e0afebf0a6473fecefe15
git checkout FETCH_HEAD
git sparse-checkout init --no-cone
git sparse-checkout set --no-cone '/*' '/source/' '/includes/' '/external/'
git submodule update --init --depth 1 `
  external/injector external/inireader external/hooking external/spdlog `
  external/filewatch external/modutils external/minidx9
git -C external/injector submodule update --init --depth 1
```

> 该提交的子模块与 master 不同：**没有** `FusionFixUtils`，但有 `filewatch`；
> 子模块初始化必须在 `premake5` 之前完成。

## 4. 打补丁

```powershell
git apply --whitespace=nowarn FileManager.patch
```

补丁包含：

- 新增 `source/SplinterCellBlacklist.FusionFix/LooseMaps.hpp`；
- `FileManager.ixx`：在 Linear 的 `CreateFileReader/FileSize/FileExists/FileTime`
  之前调用 `LooseEntry`，命中后用 `CallInner` 读磁盘。

## 5. 生成工程并编译

```powershell
./premake5.exe vs2026
& "D:\Software\Microsoft Visual Studio\MSBuild\Current\Bin\MSBuild.exe" `
  build\SplinterCellBlacklist.FusionFix.vcxproj `
  -p:Configuration=Release -p:Platform=Win32 -m -v:minimal
```

产物：

```
data\SplinterCellBlacklist.FusionFix\src\system\scripts\SplinterCellBlacklist.FusionFix.asi
```

| 项 | 值 |
| --- | --- |
| 大小 | 1,483,264 B |
| SHA-256 | `6c41101a0739d1dc…`（见 SHA256SUMS.txt） |
| 架构 | PE32 / x86 |

> 官方 ASI 5,195,600 B 多出的部分是内嵌的 zlib 压缩 PDB；本构建没有 PDB，
> 需要符号时请自行保留编译产生的 `.pdb`。

## 6. 数据与验证

```powershell
python script\build_loose_maps.py --umd-dir <已转换 UMD 目录> --out temp\build\maps
```

- 260 个关卡目录 / 273 个文件 / 75.4 MB；
- 文件内容直接取自已转换 UMD 条目，BOM/CRLF 逐字节一致；
- 单元测试 9 例 + 273 条真实数据回归全部通过（`LooseMaps` 纯路径逻辑）。

## 7. 行为

- 仅 `update\Localization\Subtitles\<map>\{tempmapcht,tempconversationcht}.xml`；
- 归档名去 `.umd` 后与目录名比较（大小写不敏感）；
- 命中写 `hits.log`（归档 + 条目，最多 2000 行）；
- 未命中返回空，完全回退原逻辑。
