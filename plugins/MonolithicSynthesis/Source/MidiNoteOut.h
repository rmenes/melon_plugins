// Melon Monolithic Synthesis - MIDI note output
//
// Turns the played note (a fractional MIDI number that moves with bends and vibrato) into MIDI
// messages for another synth: one note at a time, always with its note-off.
//  - Notes:        semitones only; a bend becomes a new note once it is clearly on it.
//  - NotesAndBend: bends and vibrato become pitch bend (the receiver's range must be +/- 2 semitones,
//                  the usual default); a move out of that range starts a new note.
// The level goes out as channel volume (CC 7), but only once it was moved away from 0 dB.
// Does not allocate: messages are kept in a fixed list until clear().
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace melon::mono
{
class MidiNoteOut
{
public:
    enum Mode { Off, Notes, NotesAndBend };

    static constexpr float kBendRange = 2.0f;   // semitones
    static constexpr int   kBendCentre = 8192;

    struct Message
    {
        int time = 0;                           // sample position
        std::array<std::uint8_t, 3> bytes {};
    };

    // Returns true when the mode changed (the caller then stops / restarts the note)
    bool setMode (int newMode) noexcept
    {
        newMode = std::clamp (newMode, (int) Off, (int) NotesAndBend);
        if (newMode == mode) return false;
        stop (0);
        mode = newMode;
        return true;
    }

    // A new note (pitch: fractional MIDI number, velocity: 0..1)
    void start (float pitch, float velocity, int time) noexcept
    {
        if (mode == Off) return;
        endNote (time);
        note = std::clamp ((int) std::lround (pitch), 0, 127);
        sendVolume (time);      // with every note: the synth may have been loaded after the last one
        sendBend (mode == NotesAndBend ? pitch - (float) note : 0.0f, time, 0);
        push (time, 0x90, note, std::clamp ((int) std::lround (velocity * 127.0f), 1, 127));
    }

    // Level of the other synth in dB. The usual MIDI volume curve: 100 = 0 dB (what synths start with), +4 dB at most.
    void setLevel (float db) noexcept
    {
        const int value = std::clamp ((int) std::lround (100.0f * std::pow (10.0f, db / 40.0f)), 0, 127);
        if (value == volume) return;
        volume = value;
        if (note >= 0) sendVolume (0);
    }

    // The note moved without a new pick. smallMove: a continuous move (bend, vibrato), not a jump.
    void move (float pitch, float velocity, bool smallMove, int time) noexcept
    {
        if (mode == Off || note < 0) return;
        const float offset = pitch - (float) note;
        if (mode == NotesAndBend && smallMove && std::fabs (offset) <= kBendRange + 0.1f)
            sendBend (offset, time, kBendStep);
        else if (std::fabs (offset) > (smallMove ? kNoteHysteresis : 0.5f))
            start (pitch, velocity, time);
    }

    void stop (int time) noexcept
    {
        endNote (time);
        sendBend (0.0f, time, 0);
    }

    int            size() const noexcept                { return count; }
    const Message& operator[] (int i) const noexcept    { return messages[(size_t) i]; }
    void           clear() noexcept                     { count = 0; }

private:
    static constexpr int   kCapacity = 512;
    static constexpr int   kVolumeDefault = 100;
    static constexpr int   kBendStep = 60;             // about 1.5 cents: skips changes nobody hears
    static constexpr float kNoteHysteresis = 0.7f;     // so a pitch between two semitones doesn't flutter

    void endNote (int time) noexcept
    {
        if (note < 0) return;
        push (time, 0x80, note, 0);
        note = -1;
    }

    void sendBend (float semitones, int time, int minChange) noexcept
    {
        const int value = std::clamp (kBendCentre + (int) std::lround (semitones / kBendRange * 8192.0f), 0, 16383);
        // nobody collects the messages: leave the rest of the list to the notes
        if (value == bend || std::abs (value - bend) < minChange || count >= kCapacity / 2) return;
        bend = value;
        push (time, 0xE0, value & 127, value >> 7);
    }

    void sendVolume (int time) noexcept
    {
        if (volume == kVolumeDefault && ! volumeUsed) return;
        volumeUsed = true;
        push (time, 0xB0, 7, volume);
    }

    void push (int time, int status, int data1, int data2) noexcept
    {
        if (count < kCapacity)
            messages[(size_t) count++] = { time, { (std::uint8_t) status, (std::uint8_t) data1, (std::uint8_t) data2 } };
    }

    int mode = Off;
    int note = -1;                                     // the note that is on, -1 = none
    int bend = kBendCentre;                            // last value sent
    int volume = kVolumeDefault;
    bool volumeUsed = false;                           // a volume was sent: keep sending it
    std::array<Message, (size_t) kCapacity> messages {};
    int count = 0;
};
} // namespace melon::mono
