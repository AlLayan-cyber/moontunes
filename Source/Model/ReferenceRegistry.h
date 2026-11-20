#pragma once

#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

namespace moontune
{

// A note of another MoonTune instance, shown as a reference (song time, edited pitch).
struct RefNote
{
    double start = 0.0, end = 0.0;
    float pitch = 60.0f;
};

// All MoonTune instances loaded in this host share this list (one process, one plug-in binary):
// each instance publishes its notes under its track name, and any other instance can show them
// behind its own notes as a read-only reference (like Melodyne's notes of other tracks).
class ReferenceRegistry
{
public:
    struct Entry
    {
        int id = 0;
        juce::String name;
        std::shared_ptr<const std::vector<RefNote>> notes;
    };

    static ReferenceRegistry& get()
    {
        static ReferenceRegistry registry;
        return registry;
    }

    int add()
    {
        const juce::ScopedLock sl (lock);
        Entry e;
        e.id = ++nextId;
        e.name = "MoonTune " + juce::String (e.id);
        e.notes = std::make_shared<const std::vector<RefNote>>();
        entries.push_back (std::move (e));
        ++changes;
        return nextId;
    }

    void remove (int id)
    {
        const juce::ScopedLock sl (lock);
        entries.erase (std::remove_if (entries.begin(), entries.end(), [id] (const Entry& e) { return e.id == id; }), entries.end());
        ++changes;
    }

    void publish (int id, const juce::String& name, std::vector<RefNote> notes)
    {
        auto shared = std::make_shared<const std::vector<RefNote>> (std::move (notes));
        const juce::ScopedLock sl (lock);
        for (auto& e : entries)
            if (e.id == id)
            {
                if (name.isNotEmpty()) e.name = name;
                e.notes = std::move (shared);
                ++changes;
            }
    }

    std::vector<Entry> list() const
    {
        const juce::ScopedLock sl (lock);
        return entries;
    }

    juce::uint64 changeCount() const
    {
        const juce::ScopedLock sl (lock);
        return changes;
    }

private:
    ReferenceRegistry() = default;
    juce::CriticalSection lock;
    std::vector<Entry> entries;
    int nextId = 0;
    juce::uint64 changes = 0;
};

} // namespace moontune
