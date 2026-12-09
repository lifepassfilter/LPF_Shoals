// Shoals (Life Pass Filter) — sounds, the User library file shared by every instance, export / import.
#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <map>
#include <vector>

namespace shoals
{
using Sound = std::map<juce::String, float>;   // parameter ID -> real value

struct Cell { juce::String name; Sound sound; };
struct Bank { juce::String name; std::vector<Cell> cells; };
struct PadSet { juce::String name; std::array<Cell, 4> corners; };   // the four pad corners together
constexpr int kCellsPerBank = 12, kMaxUserBanks = 32, kStartBanks = 8;

inline juce::var soundToVar (const Sound& s)
{
    auto* o = new juce::DynamicObject();
    for (auto& [k, v] : s) o->setProperty (k, v);
    return juce::var (o);
}

inline Sound varToSound (const juce::var& v)
{
    Sound s;
    if (auto* o = v.getDynamicObject())
        for (auto& p : o->getProperties())
            if (p.value.isDouble() || p.value.isInt() || p.value.isInt64() || p.value.isBool())
                s[p.name.toString()] = (float) (double) p.value;
    return s;
}

//==============================================================================
class Library
{
public:
    Library()
    {
        dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                  .getChildFile ("LPF").getChildFile ("Shoals");
        for (int b = 0; b < kStartBanks; ++b) banks.push_back ({ "User " + juce::String (b + 1), {} });
        load();
    }

    juce::File file() const         { return dir.getChildFile ("Shoals user banks.json"); }
    juce::File previousFile() const { return dir.getChildFile ("Shoals user banks previous.json"); }

    std::vector<Bank> banks;
    std::vector<Cell> kept;
    std::vector<PadSet> padSets;
    juce::String message;            // last problem, shown in the Banks title row
    bool readOnly = false;           // made by a newer Shoals
    bool writeFailed = false;

    //--------------------------------------------------------------------------
    void load()
    {
        lastStamp = file().getLastModificationTime();
        if (! file().existsAsFile()) return;
        auto parsed = juce::JSON::parse (file().loadFileAsString());
        if (! isLibrary (parsed))
        {
            // damaged: keep it aside and use the previous copy
            file().copyFileTo (dir.getChildFile ("Shoals user banks damaged.json"));
            parsed = juce::JSON::parse (previousFile().loadFileAsString());
            message = "The library file was damaged: the previous copy is used.";
            if (! isLibrary (parsed)) return;
        }
        readOnly = (int) parsed["version"] > kVersion;
        if (readOnly) message = "This library was made by a newer Shoals: not changed here.";
        fromVar (parsed);
    }

    // Another instance saved: read it again. Returns true when something changed.
    bool reloadIfChanged()
    {
        if (! file().existsAsFile()) return false;
        const auto t = file().getLastModificationTime();
        if (t == lastStamp) return false;
        load();
        return true;
    }

    bool save()
    {
        if (readOnly) return false;
        dir.createDirectory();
        if (file().existsAsFile()) file().copyFileTo (previousFile());
        const auto text = juce::JSON::toString (toVar(), false);
        writeFailed = ! file().replaceWithText (text);
        if (writeFailed) message = "Cannot write the library here: kept until you close. Use Export.";
        lastStamp = file().getLastModificationTime();
        return ! writeFailed;
    }

    //--------------------------------------------------------------------------
    // Undo of the last edit (any bank or corner change), until the next one
    void remember (const juce::String& what)
    {
        undoBanks = banks; undoKept = kept; undoPads = padSets; undoWhat = what; hasUndo = true;
    }
    bool undo()
    {
        if (! hasUndo) return false;
        std::swap (banks, undoBanks); std::swap (kept, undoKept); std::swap (padSets, undoPads);
        save();
        return true;
    }
    bool hasUndo = false;
    juce::String undoWhat;

    //--------------------------------------------------------------------------
    // Save new: first empty cell of bank b, else the next bank with room (new banks up to 32)
    std::pair<int, int> saveNew (int b, const Sound& s, const juce::String& baseName)
    {
        remember ("Save new");
        b = juce::jlimit (0, (int) banks.size() - 1, b);
        for (int i = 0; i < kMaxUserBanks; ++i)
        {
            const int bi = b + i;
            if (bi >= (int) banks.size())
            {
                if ((int) banks.size() >= kMaxUserBanks) break;
                banks.push_back ({ "User " + juce::String (banks.size() + 1), {} });
            }
            auto& bank = banks[(size_t) bi];
            if ((int) bank.cells.size() < kCellsPerBank)
            {
                bank.cells.push_back ({ uniqueName (baseName), s });
                save();
                return { bi, (int) bank.cells.size() - 1 };
            }
        }
        message = "Every User bank is full.";
        return { -1, -1 };
    }

    juce::String uniqueName (juce::String base) const
    {
        base = base.upToLastOccurrenceOf (" ", false, false).trim().isNotEmpty()
                   && base.fromLastOccurrenceOf (" ", false, false).containsOnly ("0123456789")
               ? base.upToLastOccurrenceOf (" ", false, false).trim() : base.trim();
        if (base.isEmpty()) base = "Sound";
        for (int n = 1;; ++n)
        {
            const auto name = base + " " + juce::String (n);
            bool used = false;
            for (auto& bk : banks) for (auto& c : bk.cells) if (c.name == name) used = true;
            if (! used) return name;
        }
    }

    juce::String uniquePadSetName (juce::String base) const
    {
        base = base.trim();
        if (base.isEmpty()) base = "Pad set";
        auto used = [this] (const juce::String& n) { for (auto& p : padSets) if (p.name == n) return true; return false; };
        if (! used (base)) return base;
        for (int n = 2;; ++n) if (! used (base + " " + juce::String (n))) return base + " " + juce::String (n);
    }

    //--------------------------------------------------------------------------
    juce::String exportTo (const juce::File& f) const
    {
        return f.replaceWithText (juce::JSON::toString (toVar(), false)) ? "Exported " + juce::String (countSounds()) + " sounds."
                                                                         : "Export: cannot write that file.";
    }

    juce::String importFrom (const juce::File& f)
    {
        if (f.getSize() > 32 * 1024 * 1024) return "Import: file too big";
        const auto text = f.loadFileAsString();
        if (text.isEmpty()) return "Import: not a text file";
        const auto v = juce::JSON::parse (text);
        if (! isLibrary (v)) return "Import: not a Shoals file";
        Library other (true);
        other.fromVar (v);
        int added = 0;
        remember ("Import");
        for (auto& ob : other.banks)
        {
            if (ob.cells.empty()) continue;
            int target = -1;
            for (size_t i = 0; i < banks.size(); ++i) if (banks[i].cells.empty()) { target = (int) i; break; }
            if (target < 0)
            {
                if ((int) banks.size() >= kMaxUserBanks) break;
                banks.push_back ({ ob.name, {} });
                target = (int) banks.size() - 1;
            }
            banks[(size_t) target].name = ob.name;
            banks[(size_t) target].cells = ob.cells;
            added += (int) ob.cells.size();
        }
        for (auto& ps : other.padSets) { auto copy = ps; copy.name = uniquePadSetName (ps.name); padSets.push_back (copy); ++added; }
        if (added == 0) return "Import: no sounds in this file";
        save();
        return "Imported " + juce::String (added) + " sounds.";
    }

private:
    explicit Library (bool) {}
    static constexpr int kVersion = 1;

    static bool isLibrary (const juce::var& v)
    {
        return v.isObject() && v["format"].toString() == "Shoals library" && v["banks"].isArray();
    }

    int countSounds() const { int n = 0; for (auto& b : banks) n += (int) b.cells.size(); return n; }

    static juce::var cellsToVar (const std::vector<Cell>& cells)
    {
        juce::Array<juce::var> arr;
        for (auto& c : cells)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", c.name);
            o->setProperty ("sound", soundToVar (c.sound));
            arr.add (juce::var (o));
        }
        return arr;
    }
    static std::vector<Cell> varToCells (const juce::var& v)
    {
        std::vector<Cell> cells;
        if (auto* a = v.getArray())
            for (auto& c : *a) cells.push_back ({ c["name"].toString(), varToSound (c["sound"]) });
        return cells;
    }

    juce::var toVar() const
    {
        auto* root = new juce::DynamicObject();
        root->setProperty ("format", "Shoals library");
        root->setProperty ("version", kVersion);
        juce::Array<juce::var> arr;
        for (auto& b : banks)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", b.name);
            o->setProperty ("cells", cellsToVar (b.cells));
            arr.add (juce::var (o));
        }
        root->setProperty ("banks", arr);
        root->setProperty ("kept", cellsToVar (kept));
        juce::Array<juce::var> pads;
        for (auto& ps : padSets)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", ps.name);
            o->setProperty ("corners", cellsToVar ({ ps.corners.begin(), ps.corners.end() }));
            pads.add (juce::var (o));
        }
        root->setProperty ("padSets", pads);
        return juce::var (root);
    }

    void fromVar (const juce::var& v)
    {
        banks.clear();
        if (auto* a = v["banks"].getArray())
            for (auto& b : *a)
            {
                Bank bank { b["name"].toString(), varToCells (b["cells"]) };
                if ((int) bank.cells.size() > kCellsPerBank) bank.cells.resize ((size_t) kCellsPerBank);
                banks.push_back (bank);
                if ((int) banks.size() >= kMaxUserBanks) break;
            }
        while ((int) banks.size() < kStartBanks) banks.push_back ({ "User " + juce::String (banks.size() + 1), {} });
        kept = varToCells (v["kept"]);
        padSets.clear();
        if (auto* a = v["padSets"].getArray())
            for (auto& ps : *a)
            {
                PadSet set { ps["name"].toString(), {} };
                const auto cells = varToCells (ps["corners"]);
                for (size_t c = 0; c < 4 && c < cells.size(); ++c) set.corners[c] = cells[c];
                padSets.push_back (set);
            }
    }

    juce::File dir;
    juce::Time lastStamp;
    std::vector<Bank> undoBanks;
    std::vector<Cell> undoKept;
    std::vector<PadSet> undoPads;
};
} // namespace shoals
