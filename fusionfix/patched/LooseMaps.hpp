// 按关卡松散的 cht 字幕查找（严格路径 update\data\Localization\Maps）
//
//   <exe>\update\data\Localization\Maps\<map>\tempmapcht.xml
//   <exe>\update\data\Localization\Maps\<map>\tempconversationcht.xml
//
// <map> 是资源 UMD 的文件名（可带或不带 .umd 后缀）。
// 只有“归档名 + 条目名 + 文件存在”同时命中才返回路径；否则返回空，
// 调用方保持原有加载逻辑。
#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>

namespace loose_maps
{
    inline std::string LowerAscii(std::string value)
    {
        for (auto& c : value)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return value;
    }

    // 只认这两个 cht 条目，其它名字一律不参与松散
    inline bool IsSubtitleEntry(const char* entry)
    {
        if (!entry || !*entry)
            return false;
        const auto name = LowerAscii(entry);
        return name == "tempmapcht.xml" || name == "tempconversationcht.xml";
    }

    // "UMDs\ADV_01.umd" / "ADV_01.umd" / "ADV_01" -> "ADV_01"
    inline std::string ArchiveStem(const std::string& archivePath)
    {
        const auto slash = archivePath.find_last_of("\\/");
        auto base = archivePath.substr(slash == std::string::npos ? 0 : slash + 1);
        const auto dot = base.rfind('.');
        if (dot != std::string::npos && LowerAscii(base.substr(dot)) == ".umd")
            base.erase(dot);
        return base;
    }

    class Resolver
    {
    public:
        explicit Resolver(std::filesystem::path exePath)
            : root_(std::move(exePath) / "update" / "data" / "Localization" / "Maps") {}

        // 命中返回相对 exe 目录的路径（update\data\Localization\Maps\<dir>\<entry>）
        std::string Resolve(const std::string& archivePath, const char* entry) const
        {
            if (!IsSubtitleEntry(entry))
                return {};
            const auto stem = ArchiveStem(archivePath);
            if (stem.empty())
                return {};
            Load();
            const auto it = dirs_.find(LowerAscii(stem));
            if (it == dirs_.end())
                return {};
            std::error_code ec;
            const auto file = root_ / it->second / entry;
            if (!std::filesystem::is_regular_file(file, ec) || ec)
                return {};
            return "update\\data\\Localization\\Maps\\" + it->second + "\\" + entry;
        }

        const std::filesystem::path& root() const { return root_; }

    private:
        void Load() const
        {
            std::call_once(once_, [this]()
            {
                std::error_code ec;
                for (auto it = std::filesystem::directory_iterator(root_, ec);
                     !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
                {
                    std::error_code dirEc;
                    if (!it->is_directory(dirEc) || dirEc)
                        continue;
                    const auto name = it->path().filename().string();
                    const auto key = LowerAscii(ArchiveStem(name));
                    if (!key.empty())
                        dirs_.emplace(key, name);
                }
            });
        }

        std::filesystem::path root_;
        mutable std::once_flag once_;
        mutable std::unordered_map<std::string, std::string> dirs_;
    };
}
