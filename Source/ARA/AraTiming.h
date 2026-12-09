#pragma once

#include <cmath>
#include <cstdint>

namespace moontune
{

// Where an ARA playback region starts and ends on the song timeline, in samples.
//
// A region can start between two samples (positions in beats on a tempo grid: in Fender Studio
// Pro an event at 27.5474646 beats, 120 BPM, starts at sample 661139.15 at 48 kHz). The host lays
// the event's audio out from the first sample at or after that time, and so does Melodyne; JUCE's
// getSampleRange() rounds to the nearest sample instead, which put MoonTune's whole output one
// sample early there (heard as phasey highs against the original or another plug-in, and a
// broken null test). The small tolerance keeps exact sample positions computed in floating point
// from moving to the next sample.
inline std::int64_t firstSampleAtOrAfter (double seconds, double sampleRate)
{
    return (std::int64_t) std::ceil (seconds * sampleRate - 1.0e-6);
}

} // namespace moontune
