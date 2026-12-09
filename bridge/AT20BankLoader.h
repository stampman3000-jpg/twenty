#pragma once
// Self-contained JSON expansion bank & category browser for Twenty / Twenty FX.
// Scans <plugin folder>/Content/banks/ (and <plugin folder>/banks/) using POSIX
// dirent/stat (GLIBC-2.27 safe, zero external dependencies, never called on audio thread).
//
// Supported expansion formats:
//   1. Pack JSON file:   { "pack"|"title": "Braindance", "base": {...},
//                          "presets"|"candidates": [ { "name", "category", "params"|"knobs", "settings", "cables" } ] }
//   2. Folder of JSONs:  Content/banks/<PackName>/*.json or <PackName>/<Category>/*.json
//                        (AT20V single-preset JSONs or pack JSONs)

#include "AT20Params.h"
#include "AT20Presets.generated.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <dirent.h>
#include <sys/stat.h>

namespace at20 {

namespace mini_json {

struct Value
{
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool b = false;
    double num = 0.0;
    std::string str;
    std::vector<Value> arr;
    std::map<std::string, Value> obj;

    const Value* get (const std::string& k) const
    {
        if (type != Object) return nullptr;
        auto it = obj.find (k);
        return it == obj.end() ? nullptr : &it->second;
    }
    std::string strOr (const std::string& k, const std::string& def = "") const
    {
        const Value* v = get (k);
        return (v && v->type == String) ? v->str : def;
    }
};

class Parser
{
public:
    explicit Parser (const std::string& src) : s_ (src) {}

    bool parse (Value& out)
    {
        skipWs();
        if (! parseVal (out, 0)) return false;
        skipWs();
        return pos_ == s_.size();
    }

private:
    void skipWs()
    {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\r' || s_[pos_] == '\n'))
            ++pos_;
    }

    bool parseVal (Value& out, int depth)
    {
        if (depth > 32 || pos_ >= s_.size()) return false;
        skipWs();
        if (pos_ >= s_.size()) return false;
        const char c = s_[pos_];
        if (c == '{') return parseObj (out, depth + 1);
        if (c == '[') return parseArr (out, depth + 1);
        if (c == '"') { out.type = Value::String; return parseStr (out.str); }
        if (c == 't' && s_.compare (pos_, 4, "true") == 0)  { pos_ += 4; out.type = Value::Bool; out.b = true; return true; }
        if (c == 'f' && s_.compare (pos_, 5, "false") == 0) { pos_ += 5; out.type = Value::Bool; out.b = false; return true; }
        if (c == 'n' && s_.compare (pos_, 4, "null") == 0)  { pos_ += 4; out.type = Value::Null; return true; }
        if (c == '-' || (c >= '0' && c <= '9')) return parseNum (out);
        return false;
    }

    bool parseStr (std::string& out)
    {
        if (pos_ >= s_.size() || s_[pos_] != '"') return false;
        ++pos_;
        out.clear();
        while (pos_ < s_.size())
        {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\')
            {
                if (pos_ >= s_.size()) return false;
                char e = s_[pos_++];
                switch (e)
                {
                    case '"': case '\\': case '/': out.push_back (e); break;
                    case 'b': out.push_back ('\b'); break;
                    case 'f': out.push_back ('\f'); break;
                    case 'n': out.push_back ('\n'); break;
                    case 'r': out.push_back ('\r'); break;
                    case 't': out.push_back ('\t'); break;
                    case 'u':
                        if (pos_ + 4 > s_.size()) return false;
                        // Keep ASCII escapes; replace non-ASCII with space for MPC LCD safety.
                        {
                            unsigned cp = 0;
                            for (int i = 0; i < 4; ++i)
                            {
                                char h = s_[pos_++];
                                cp <<= 4;
                                if (h >= '0' && h <= '9') cp |= (unsigned) (h - '0');
                                else if (h >= 'a' && h <= 'f') cp |= (unsigned) (h - 'a' + 10);
                                else if (h >= 'A' && h <= 'F') cp |= (unsigned) (h - 'A' + 10);
                                else return false;
                            }
                            if (cp >= 32 && cp < 127) out.push_back ((char) cp);
                            else out.push_back (' ');
                        }
                        break;
                    default: return false;
                }
            }
            else
            {
                out.push_back (c);
            }
        }
        return false;
    }

    bool parseNum (Value& out)
    {
        const char* start = s_.c_str() + pos_;
        char* end = nullptr;
        const double v = std::strtod (start, &end);
        if (end == start) return false;
        pos_ = (size_t) (end - s_.c_str());
        out.type = Value::Number;
        out.num = v;
        return true;
    }

    bool parseArr (Value& out, int depth)
    {
        ++pos_; // '['
        out.type = Value::Array;
        out.arr.clear();
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
        while (pos_ < s_.size())
        {
            Value elem;
            if (! parseVal (elem, depth)) return false;
            out.arr.push_back (std::move (elem));
            skipWs();
            if (pos_ < s_.size() && s_[pos_] == ',') { ++pos_; continue; }
            if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
            return false;
        }
        return false;
    }

    bool parseObj (Value& out, int depth)
    {
        ++pos_; // '{'
        out.type = Value::Object;
        out.obj.clear();
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
        while (pos_ < s_.size())
        {
            skipWs();
            std::string key;
            if (! parseStr (key)) return false;
            skipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') return false;
            ++pos_;
            Value val;
            if (! parseVal (val, depth)) return false;
            out.obj[std::move (key)] = std::move (val);
            skipWs();
            if (pos_ < s_.size() && s_[pos_] == ',') { ++pos_; continue; }
            if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
            return false;
        }
        return false;
    }

    const std::string& s_;
    size_t pos_ = 0;
};

} // namespace mini_json

struct BankPreset
{
    std::string name;
    std::string category;
    std::array<float, kPresetParamCount> values {};
};

struct PresetBank
{
    std::string name;
    bool isFactory = false;
    std::vector<BankPreset> presets;
};

class BankManager
{
public:
    static constexpr int kPageSize = 8;

    void init (bool isFx, const std::string& pluginFolder, const std::vector<std::string>& paramIds)
    {
        isFx_ = isFx;
        pluginFolder_ = pluginFolder;
        paramIdMap_.clear();
        for (size_t i = 0; i < paramIds.size() && i < (size_t) kPresetParamCount; ++i)
            paramIdMap_[paramIds[i]] = (int) i;
        rescan();
    }

    void rescan()
    {
        const std::string prevBankName = (bankIdx_ >= 0 && bankIdx_ < (int) banks_.size()) ? banks_[(size_t) bankIdx_].name : "Factory";
        banks_.clear();
        addFactoryBank();

        if (! pluginFolder_.empty())
        {
            scanBanksDir (pluginFolder_ + "/Content/banks");
            scanBanksDir (pluginFolder_ + "/banks");

            // Persistent user expansion folder on the same drive (survives plugin updates!):
            // e.g. /media/EOS_DIGITAL/VST2 Plugins/Stampman3000 - VST - Twenty
            //   -> /media/EOS_DIGITAL/MPC Documents/Twenty Banks
            const std::string driveRoot = driveRootFromPluginFolder (pluginFolder_);
            if (! driveRoot.empty())
            {
                scanBanksDir (driveRoot + "/MPC Documents/Twenty Banks");
                scanBanksDir (driveRoot + "/MPC Documents/Plugin Presets/Instruments/Stampman3000 - VST - Twenty");
            }
        }
        scanBanksDir ("/sdcard/MPC Documents/Twenty Banks");
        scanBanksDir ("/nvme/MPC Documents/Twenty Banks");

        // Restore previous bank selection if still present.
        bankIdx_ = 0;
        for (size_t i = 0; i < banks_.size(); ++i)
        {
            if (banks_[i].name == prevBankName) { bankIdx_ = (int) i; break; }
        }
        catIdx_ = 0;
        page_ = 0;
        rebuildCategories();
    }

    int bankCount() const { return (int) banks_.size(); }
    const std::vector<PresetBank>& banks() const { return banks_; }
    int currentBankIdx() const { return bankIdx_; }
    int currentCatIdx() const { return catIdx_; }
    int currentPage() const { return page_; }
    int pageCount() const
    {
        const int n = (int) filtered_.size();
        return std::max (1, (n + kPageSize - 1) / kPageSize);
    }

    const PresetBank& currentBank() const { return banks_[(size_t) bankIdx_]; }

    std::string bankLabel() const
    {
        if (banks_.empty()) return "Factory (0)";
        char buf[64];
        std::snprintf (buf, sizeof (buf), "%.18s (%d)", currentBank().name.c_str(), (int) currentBank().presets.size());
        return buf;
    }

    std::string categoryLabel() const
    {
        if (categories_.empty()) return "All (0)";
        char buf[64];
        std::snprintf (buf, sizeof (buf), "%.16s (%d)", categories_[(size_t) catIdx_].c_str(), (int) filtered_.size());
        return buf;
    }

    std::string currentPresetLabel() const
    {
        if (loadedName_.empty()) return "Init (Normal)";
        if (loadedCat_.empty()) return loadedName_;
        char buf[64];
        std::snprintf (buf, sizeof (buf), "%.18s [%.10s]", loadedName_.c_str(), loadedCat_.c_str());
        return buf;
    }

    std::string pageLabel() const
    {
        char buf[32];
        std::snprintf (buf, sizeof (buf), "Page %d / %d", page_ + 1, pageCount());
        return buf;
    }

    std::string slotLabel (int slot) const
    {
        const int idx = page_ * kPageSize + slot;
        if (slot < 0 || slot >= kPageSize || idx < 0 || idx >= (int) filtered_.size())
            return "";
        const int pi = filtered_[(size_t) idx];
        const auto& p = currentBank().presets[(size_t) pi];
        const bool isActive = (bankIdx_ == activeBank_ && pi == activePresetIdx_);
        char buf[64];
        std::snprintf (buf, sizeof (buf), "%s%02d %.16s [%.8s]",
                       isActive ? "> " : "  ", idx + 1, p.name.c_str(), p.category.c_str());
        return buf;
    }

    void setLoadedInfo (const std::string& name, const std::string& cat, int bIdx = -1, int pIdx = -1)
    {
        loadedName_ = name;
        loadedCat_ = cat;
        activeBank_ = bIdx;
        activePresetIdx_ = pIdx;
    }

    void stepBank (int delta)
    {
        if (banks_.empty()) return;
        bankIdx_ = (bankIdx_ + delta + (int) banks_.size()) % (int) banks_.size();
        catIdx_ = 0;
        page_ = 0;
        rebuildCategories();
    }

    void stepCategory (int delta)
    {
        if (categories_.empty()) return;
        catIdx_ = (catIdx_ + delta + (int) categories_.size()) % (int) categories_.size();
        page_ = 0;
        rebuildFiltered();
    }

    void stepPage (int delta)
    {
        const int pc = pageCount();
        page_ = (page_ + delta + pc) % pc;
    }

    const BankPreset* selectSlot (int slot)
    {
        const int idx = page_ * kPageSize + slot;
        if (slot < 0 || slot >= kPageSize || idx < 0 || idx >= (int) filtered_.size())
            return nullptr;
        const int pi = filtered_[(size_t) idx];
        const auto& p = currentBank().presets[(size_t) pi];
        setLoadedInfo (p.name, p.category, bankIdx_, pi);
        return &p;
    }

    const BankPreset* stepPreset (int delta)
    {
        if (filtered_.empty()) return nullptr;
        int curPos = -1;
        if (bankIdx_ == activeBank_)
        {
            for (size_t i = 0; i < filtered_.size(); ++i)
                if (filtered_[i] == activePresetIdx_) { curPos = (int) i; break; }
        }
        int nextPos = (curPos < 0) ? (delta >= 0 ? 0 : (int) filtered_.size() - 1)
                                   : (curPos + delta + (int) filtered_.size()) % (int) filtered_.size();
        page_ = nextPos / kPageSize;
        const int pi = filtered_[(size_t) nextPos];
        const auto& p = currentBank().presets[(size_t) pi];
        setLoadedInfo (p.name, p.category, bankIdx_, pi);
        return &p;
    }

private:
    static bool isDir (const std::string& p)
    {
        struct stat st {};
        return ::stat (p.c_str(), &st) == 0 && S_ISDIR (st.st_mode);
    }

    static bool isFile (const std::string& p)
    {
        struct stat st {};
        return ::stat (p.c_str(), &st) == 0 && S_ISREG (st.st_mode);
    }

    static bool endsWithCI (const std::string& s, const std::string& suf)
    {
        if (s.size() < suf.size()) return false;
        for (size_t i = 0; i < suf.size(); ++i)
            if (std::tolower ((unsigned char) s[s.size() - suf.size() + i]) != std::tolower ((unsigned char) suf[i]))
                return false;
        return true;
    }

    static std::string stemOf (const std::string& filename)
    {
        const size_t dot = filename.rfind ('.');
        return dot == std::string::npos ? filename : filename.substr (0, dot);
    }

    static std::vector<std::string> listDirSorted (const std::string& dir)
    {
        std::vector<std::string> entries;
        DIR* d = ::opendir (dir.c_str());
        if (! d) return entries;
        while (struct dirent* e = ::readdir (d))
        {
            const char* n = e->d_name;
            if (! n || n[0] == '.') continue;
            entries.emplace_back (n);
        }
        ::closedir (d);
        std::sort (entries.begin(), entries.end());
        return entries;
    }

    static std::array<float, kPresetParamCount> initDefaults()
    {
        // Program 0 ("Init (Normal)") holds exact default plain values for all 99 preset params.
        return kFactoryPresets[0].values;
    }

    static int colorNameToIdx (const std::string& c)
    {
        if (c == "blue") return 1;
        if (c == "yellow") return 2;
        if (c == "green") return 3;
        if (c == "white") return 4;
        if (c == "black") return 5;
        return 0; // red
    }

    static int inputJackNameToSlot (const std::string& name)
    {
        for (int i = 0; i < kNumInputJacks; ++i)
            if (std::strcmp (dh::layout::jacks[kInputJackIds[i]].id, name.c_str()) == 0)
                return i;
        return -1;
    }

    static int outputJackNameToChoice (const std::string& name)
    {
        for (int o = 0; o < kNumOutputJacks; ++o)
            if (std::strcmp (dh::layout::jacks[kOutputJackIds[o]].id, name.c_str()) == 0)
                return o + 1; // 1..20 (0 = Normalled)
        return 0;
    }

    void applyParamObj (std::array<float, kPresetParamCount>& vals, const mini_json::Value& obj, bool upstreamQualityScale) const
    {
        if (obj.type != mini_json::Value::Object) return;
        for (const auto& kv : obj.obj)
        {
            if (kv.second.type != mini_json::Value::Number && kv.second.type != mini_json::Value::Bool) continue;
            const float fval = (kv.second.type == mini_json::Value::Bool) ? (kv.second.b ? 1.0f : 0.0f) : (float) kv.second.num;
            auto it = paramIdMap_.find (kv.first);
            if (it != paramIdMap_.end())
            {
                if (upstreamQualityScale && kv.first == "quality")
                    vals[(size_t) it->second] = ((int) std::lround (fval) >= 1) ? 2.0f : 1.0f;
                else
                    vals[(size_t) it->second] = fval;
            }
        }
    }

    static void applyCables (std::array<float, kPresetParamCount>& vals, const mini_json::Value& arr)
    {
        if (arr.type != mini_json::Value::Array) return;
        for (const auto& cb : arr.arr)
        {
            if (cb.type != mini_json::Value::Object) continue;
            const int inSlot = inputJackNameToSlot (cb.strOr ("dst"));
            const int outChoice = outputJackNameToChoice (cb.strOr ("src"));
            if (inSlot >= 0 && outChoice > 0)
            {
                vals[(size_t) (P_PATCH_SRC_BASE + inSlot)] = (float) outChoice;
                vals[(size_t) (P_PATCH_COL_BASE + inSlot)] = (float) colorNameToIdx (cb.strOr ("color", "red"));
            }
        }
    }

    BankPreset buildPresetFromObj (const mini_json::Value& obj, const mini_json::Value* baseObj,
                                   const std::string& fallbackName, const std::string& fallbackCat) const
    {
        BankPreset bp;
        bp.name = obj.strOr ("name", fallbackName);
        bp.category = obj.strOr ("category", fallbackCat.empty() ? "User" : fallbackCat);
        bp.values = initDefaults();

        if (baseObj) applyParamObj (bp.values, *baseObj, false);
        if (const auto* params = obj.get ("params")) applyParamObj (bp.values, *params, false);
        if (const auto* knobs = obj.get ("knobs")) applyParamObj (bp.values, *knobs, false);
        if (const auto* settings = obj.get ("settings")) applyParamObj (bp.values, *settings, true);
        if (const auto* cables = obj.get ("cables")) applyCables (bp.values, *cables);
        return bp;
    }

    bool loadJsonFileIntoBank (const std::string& path, const std::string& fallbackName,
                               const std::string& fallbackCat, PresetBank& bank, bool allowPackRename) const
    {
        std::ifstream fh (path, std::ios::in | std::ios::binary);
        if (! fh) return false;
        std::ostringstream ss;
        ss << fh.rdbuf();
        const std::string text = ss.str();
        if (text.empty()) return false;

        mini_json::Value root;
        mini_json::Parser parser (text);
        if (! parser.parse (root) || root.type != mini_json::Value::Object) return false;

        const mini_json::Value* list = root.get ("presets");
        const bool isCandidates = (list == nullptr && root.get ("candidates") != nullptr);
        if (isCandidates) list = root.get ("candidates");

        if (list && list->type == mini_json::Value::Array)
        {
            if (allowPackRename)
            {
                const std::string pname = root.strOr ("pack", root.strOr ("title", ""));
                if (! pname.empty()) bank.name = pname;
            }
            const mini_json::Value* baseObj = root.get ("base");
            for (size_t i = 0; i < list->arr.size(); ++i)
            {
                const auto& item = list->arr[i];
                if (item.type != mini_json::Value::Object) continue;
                // In design.json packs, respect "pick": false (skip spares).
                if (const auto* pick = item.get ("pick"))
                    if (pick->type == mini_json::Value::Bool && ! pick->b) continue;
                bank.presets.push_back (buildPresetFromObj (item, baseObj, fallbackName, fallbackCat));
            }
            return ! bank.presets.empty();
        }

        // Single-preset JSON file (AT20V or params format).
        if (root.get ("knobs") || root.get ("params") || root.get ("settings"))
        {
            bank.presets.push_back (buildPresetFromObj (root, nullptr, fallbackName, fallbackCat));
            return true;
        }
        return false;
    }

    void scanSubdirIntoBank (const std::string& dir, const std::string& categoryHint, PresetBank& bank) const
    {
        for (const auto& entry : listDirSorted (dir))
        {
            const std::string full = dir + "/" + entry;
            if (isDir (full))
                scanSubdirIntoBank (full, entry, bank);
            else if (isFile (full) && endsWithCI (entry, ".json"))
                loadJsonFileIntoBank (full, stemOf (entry), categoryHint, bank, false);
        }
    }

    static std::string driveRootFromPluginFolder (const std::string& folder)
    {
        // Walk up past ".../VST2 Plugins/<PluginFolder>" or ".../Synths/<PluginFolder>" to the drive root.
        const char* markers[] = { "/VST2 Plugins/", "/Synths/" };
        for (const char* m : markers)
        {
            const size_t pos = folder.find (m);
            if (pos != std::string::npos && pos > 0)
                return folder.substr (0, pos);
        }
        return "";
    }

    bool hasBankNamed (const std::string& name) const
    {
        for (const auto& b : banks_)
            if (b.name == name) return true;
        return false;
    }

    void scanBanksDir (const std::string& dir)
    {
        if (! isDir (dir)) return;
        for (const auto& entry : listDirSorted (dir))
        {
            const std::string full = dir + "/" + entry;
            PresetBank bank;
            if (isFile (full) && endsWithCI (entry, ".json"))
            {
                bank.name = stemOf (entry);
                if (loadJsonFileIntoBank (full, bank.name, "User", bank, true) && ! bank.presets.empty() && ! hasBankNamed (bank.name))
                    banks_.push_back (std::move (bank));
            }
            else if (isDir (full))
            {
                bank.name = entry;
                scanSubdirIntoBank (full, "User", bank);
                if (! bank.presets.empty() && ! hasBankNamed (bank.name))
                    banks_.push_back (std::move (bank));
            }
        }
    }

    void addFactoryBank()
    {
        PresetBank fb;
        fb.name = "Factory";
        fb.isFactory = true;
        if (isFx_)
        {
            std::vector<int> order;
            for (int i = 0; i < kFactoryPresetCount; ++i)
                if (kFactoryPresets[i].fxOrder >= 0) order.push_back (i);
            std::stable_sort (order.begin(), order.end(), [] (int a, int b) {
                return kFactoryPresets[a].fxOrder < kFactoryPresets[b].fxOrder;
            });
            for (int idx : order)
                fb.presets.push_back ({ kFactoryPresets[idx].name, kFactoryPresets[idx].category, kFactoryPresets[idx].values });
        }
        else
        {
            for (int i = 0; i < kFactoryPresetCount; ++i)
                fb.presets.push_back ({ kFactoryPresets[i].name, kFactoryPresets[i].category, kFactoryPresets[i].values });
        }
        banks_.push_back (std::move (fb));
    }

    void rebuildCategories()
    {
        categories_.clear();
        categories_.push_back ("All");
        if (bankIdx_ >= 0 && bankIdx_ < (int) banks_.size())
        {
            std::vector<std::string> cats;
            for (const auto& p : banks_[(size_t) bankIdx_].presets)
                if (! p.category.empty()) cats.push_back (p.category);
            std::sort (cats.begin(), cats.end());
            cats.erase (std::unique (cats.begin(), cats.end()), cats.end());
            for (auto& c : cats) categories_.push_back (std::move (c));
        }
        catIdx_ = 0;
        rebuildFiltered();
    }

    void rebuildFiltered()
    {
        filtered_.clear();
        if (bankIdx_ < 0 || bankIdx_ >= (int) banks_.size()) return;
        const auto& presets = banks_[(size_t) bankIdx_].presets;
        const bool all = (catIdx_ <= 0 || catIdx_ >= (int) categories_.size());
        const std::string want = all ? "" : categories_[(size_t) catIdx_];
        for (size_t i = 0; i < presets.size(); ++i)
            if (all || presets[i].category == want)
                filtered_.push_back ((int) i);
        if (page_ >= pageCount()) page_ = 0;
    }

    bool isFx_ = false;
    std::string pluginFolder_;
    std::map<std::string, int> paramIdMap_;
    std::vector<PresetBank> banks_;
    std::vector<std::string> categories_;
    std::vector<int> filtered_;
    int bankIdx_ = 0;
    int catIdx_ = 0;
    int page_ = 0;
    int activeBank_ = 0;
    int activePresetIdx_ = 0;
    std::string loadedName_ = "Init (Normal)";
    std::string loadedCat_ = "Init";
};

} // namespace at20
