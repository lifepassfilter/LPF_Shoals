// One plain sentence per control: shown in the hint bar and read by screen readers.
#pragma once
#include <juce_core/juce_core.h>
#include <map>

namespace shoalsui
{
inline juce::String describe (juce::String id)
{
    // per stream controls share one sentence: s3_tone -> _tone
    if (id.startsWithChar ('s') && id.containsChar ('_') && id.substring (1, 2).containsOnly ("123456789"))
        id = id.fromFirstOccurrenceOf ("_", true, false);

    // LFO per stream controls share one sentence: l2_phase -> lfo_phase
    if (id.length() > 3 && id[0] == 'l' && juce::String ("1234").containsChar (id[1]) && id[2] == '_'
        && (id.endsWith ("_phase") || id.endsWith ("_ratevar") || id.endsWith ("_mask")))
        id = "lfo" + id.fromFirstOccurrenceOf ("_", true, false);

    static const std::map<juce::String, juce::String> d
    {
        // play
        { "drone",     "On: the instrument sounds all the time. Off: it sounds only while a MIDI note is held, and rests (almost no CPU) between notes." },
        { "fadeIn",    "With Drone off: how long the sound takes to open when a note starts." },
        { "fadeOut",   "With Drone off: how long the sound takes to close after the last note ends." },
        { "padX",      "The pad dot, left to right. Automate it to move between the corner sounds." },
        { "padY",      "The pad dot, bottom to top. Automate it to move between the corner sounds." },
        { "glide",     "How long every change takes to arrive: recalled sounds, pad moves, your own moves and notes. 0 = at once." },
        { "lockLoc",   "While on, the pad leaves the places of the loops alone; everything else still blends." },
        { "lockPitch", "While on, the pad leaves every stream's pitch alone; everything else still blends." },
        { "out",       "Output level. Recalling a sound never moves it." },
        // all streams
        { "freeze",    "Holds the playhead where it is; the grains keep sounding at that spot." },
        { "freezeAll", "Holds everything that moves the reading places: playhead, scanning, motion, Jitter and Jump. LFOs and tone keep working." },
        { "streams",   "How many of the nine streams play." },
        { "location",  "Where the playhead is set in the sample, from start to end." },
        { "speed",     "How fast and which way the playhead travels. Near the top it stands still, half way is real time, the ends are 80 times faster." },
        { "jitter",    "Random timing of the grains, for every stream. Above 1 it also scatters each grain's pitch." },
        { "jump",      "How far each grain may land at random around its stream's reading point." },
        { "distPM",    "Left: the streams close in on the playhead until they all read the same spot. Right: they spread up to four times further apart." },
        { "density",   "At 0 each stream uses its own Density. Above 0, every stream uses this: how many of its grains overlap." },
        { "grainHz",   "At 0 each stream fires grains at its own speed. Above 0, every stream fires this many grains per second." },
        { "scan",      "How fast the reading points run through their loops, in times the sample's own speed. Multiplies every stream's own scan. 0 = stopped, left = backwards." },
        { "pitchMode", "Warp: pitch and time are separate (granular). Tape: a stream played lower also reads its loop slower, like a slowed-down tape; notes slow the playhead too." },
        { "tapeGrains", "With Tape: the grain clock (Own speed) follows the pitch too, so lower streams also fire fewer grains." },
        { "shape",     "Moves the grain window of every stream together, from soft (hann) toward percussive (perc)." },
        // stream
        { "_semi",     "This stream's pitch in semitones. Notes transpose every stream on top of this." },
        { "_oct",      "This stream's octave." },
        { "_cents",    "Fine pitch of this stream, up to 50 cents either way." },
        { "_rate",     "Own speed: how many grains per second this stream fires (unless Grain Hz is above 0)." },
        { "_dens",     "How many of this stream's grains overlap. Low = separate clicks, high = smooth and continuous." },
        { "_jit",      "This stream's own random grain timing, added to Jitter." },
        { "_jump",     "This stream's own random jump around its reading point, added to Jump." },
        { "_width",    "The length of this stream's loop. Also changed by dragging a loop edge on the map." },
        { "_offset",   "This stream's own offset from its place around the playhead. Also changed by dragging a loop on the map." },
        { "_tone",     "This stream's tone: left darker, right thinner and brighter." },
        { "_vol",      "This stream's level." },
        { "_shape",    "This stream's grain window, from hann through gauss, triangle and trapezoid to perc." },
        { "_scan",     "This stream's scan speed through its loop, in times the sample's speed; Scan +/- multiplies it." },
        { "_frz",      "Freeze: this stream's loop stays where it is in the sample while the playhead travels on. Hold: its reading point stops too, so it repeats one spot." },
        { "_level",    "This stream's fader, after everything else: in the mix and in its own output pair." },
        { "_mute",     "Silences this stream. It keeps moving underneath, so it comes back where it would be." },
        { "_solo",     "Plays only the soloed streams. Alt-click: solo this one alone." },
        { "_az",       "With Place by: Each stream, where this stream is heard around you. 0 = front." },
        { "_el",       "With Place by: Each stream, how high this stream is heard. Above 0 = above ear level." },
        // per stream rows
        { "wTone",     "How far each stream's tone wanders away from what you drew, on its own." },
        { "wVol",      "How far each stream's level wanders away from what you drew, on its own." },
        { "wDens",     "How far each stream's density wanders, up to four times more or less." },
        { "wSpeed",    "Adds a scan speed that wanders per stream, up to 2 times either way." },
        // locations
        { "distance",  "How far apart the streams' loops sit (the space between neighbours). 0 = all on the playhead." },
        { "locWidth",  "Scales every loop: 0.5 = the streams' own sizes, lower toward a point, higher toward the whole sample." },
        { "locAmount", "How far the streams move from even spacing toward the distribution. Above 100 % they can land anywhere in the sample." },
        { "distribution", "Where the streams go: evenly spaced, in clusters, or at random places." },
        { "locSeed",   "Picks a different layout for cluster and random. Shuffle steps it." },
        { "scanShape", "The path of the reading point through its loop: ramp, back and forth (triangle), or random." },
        { "fitSample", "On: when the streams reach further than the sample is long, places, loop widths and jumps shrink in proportion, so short samples are read fully and any sound works with any sample." },
        { "edges",     "What happens at the ends of the sample: clamp keeps loops inside, wrap goes round, fold reflects." },
        // motion
        { "mType",     "How every stream rises and falls: swell (to silence and back), breathe (never silent), pulse (short rises), wave (the streams take turns)." },
        { "mAmount",   "How much motion overall. 0 = none." },
        { "mDrift",    "A slow, chaotic wander of each stream's motion speed." },
        { "mRate",     "The speed of every motion loop." },
        { "mRest",     "The typical length of a rest, a time a stream stays quiet. 0 = off." },
        { "couple",    "Makes the streams react to each other. Right: fills, so at least Couple voices streams sound. Left: thins, so at most that many are loud." },
        { "cplVoices", "How many streams Couple fills toward or thins to." },
        { "coupleAs",  "object: one stream responds, a clear figure. texture: every stream responds a little." },
        { "waveW",     "In wave: how many streams overlap. 2 = neighbours only, higher = more floating." },
        { "waveDir",   "In wave: direction and speed of the turns. Middle = stopped." },
        { "floor",     "In swell: fills the valleys, lifting the streams nearest their peak when the whole sound would dip too low." },
        { "mSize",     "The set of loop lengths the motion uses: short, medium or long." },
        { "mvVol",     "How much the motion moves each stream's volume. Below 0 it is inverted." },
        { "mvScan",    "The motion pushes the scan speed. Plus: louder streams read faster." },
        { "mvDens",    "The motion changes each stream's density." },
        { "mvTone",    "The motion changes the tone: quiet streams darker on one side, thinner on the other." },
        // space · tone
        { "spread",    "Fans the active streams across the stereo field (or around the room with Place by: Spread)." },
        { "gWidth",    "Each grain lands at a random place around its stream. 0 = a point." },
        { "tone",      "Tone of every stream: 0 = open, left darker, right thinner and brighter." },
        { "age",       "Wear like an old tape: wow, flutter, scrape, drift and short dropouts, growing slowly at first." },
        // LFOs
        { "l1_on",     "Pitch LFO on or off." },
        { "l1_shape",  "The Pitch LFO's wave: sine, pulse, saw or sample and hold." },
        { "l1_rate",   "How fast the Pitch LFO swings." },
        { "l1_depth",  "How far the pitch swings each way, in semitones. Negative turns the wave upside down." },
        { "l1_centre", "The pitch the LFO swings around, in semitones." },
        { "pitchCont", "Off (per grain): each grain keeps the pitch it was born with. On (continuous): sounding grains follow the LFO and notes, so long grains bend." },
        { "l2_on",     "Playhead LFO on or off." },
        { "l2_shape",  "The Playhead LFO's wave." },
        { "l2_rate",   "How fast the Playhead LFO swings." },
        { "phMode",    "Speed: the LFO changes how fast the playhead travels. Pos: it swings the streams around the playhead (works with Freeze)." },
        { "l2_depth",  "Speed mode: how far the travel speed swings, in octaves (1 = times or divided by 2)." },
        { "l2_centre", "Speed mode: a speed added in the middle of the swing. 0 = no effect." },
        { "l2_posDepth",  "Pos mode: how far the streams swing each way, in time." },
        { "l2_posCentre", "Pos mode: where the swing is centred, ahead (+) or behind (-) the playhead." },
        { "l3_on",     "Bottom drift on or off: moves the low end of the Pitch LFO's range." },
        { "l3_shape",  "Bottom drift wave." },
        { "l3_rate",   "How fast the low end drifts." },
        { "l3_depth",  "How far the low end drifts, in octaves." },
        { "l3_centre", "A fixed shift of the low end, in octaves. 0 = no effect." },
        { "l4_on",     "Top drift on or off: moves the high end of the Pitch LFO's range." },
        { "l4_shape",  "Top drift wave." },
        { "l4_rate",   "How fast the high end drifts." },
        { "l4_depth",  "How far the high end drifts, in octaves." },
        { "l4_centre", "A fixed shift of the high end, in octaves. 0 = no effect." },
        { "lfo_phase",   "Spreads this LFO over the streams: 0 = they all move together, 100 % = each one is further along the cycle." },
        { "lfo_ratevar", "Gives each stream its own LFO speed (up to half faster or slower), so they drift apart over time." },
        { "lfo_mask",    "Which streams this LFO moves." },
        { "lfoSmooth", "The time the LFO values glide. 0 = off." },
        // multichannel
        { "output",    "Output format: stereo, rings of speakers, Ambisonics (AmbiX), 5.1 to 9.1.6, mix + stream stems, or one stream per channel. Set the track's channel count to match." },
        { "placeBy",   "What decides where each grain is heard: Spread, each stream's own direction, the loop's place in the sample, the reading point, pitch or tone." },
        { "height",    "How high grains are heard (formats with height): flat, dome, sphere (above and below), by pitch, by motion level, or by stream order." },
        { "spWidth",   "How wide the placement is around you. 0 = everything in front." },
        { "scatter",   "Moves each stream to its own fixed random direction." },
        { "rotate",    "Turns the whole picture around you, in degrees per second." },
        { "frontCentre", "Rings: speaker 1 straight ahead (otherwise the first pair straddles the front)." },
        { "useCentre", "Surround: use the centre speaker for panning." },
        { "lfe",       "Surround: send the low end of the mix to the LFE channel." },
        // views and actions
        { "map",       "The map: the whole sample on top, then one lane per stream. Drag a loop to move it, an edge to resize it, double-click to reset. Alt-click changes the display rate." },
        { "space",     "Where each stream is heard. Stereo: pan, level (filled), motion (line) and what Couple and Rest leave (band). Other formats: the room seen from above." },
        { "pad",       "The XY pad: each corner holds a sound, the dot blends between them. Arrows move the dot (Shift for fine steps); 1 to 4 jump to a corner." },
        { "bars",      "Nine bars, one per stream. Drag across to draw; Left and Right choose a stream, Up and Down change it, M mutes it, S solos it." }
    };
    const auto it = d.find (id);
    return it != d.end() ? it->second : juce::String();
}
}
