#!/usr/bin/env python3
"""Generate three short, original stereo WAV tracks for headphone testing."""

from array import array
from math import exp, pi, sin
from pathlib import Path
import wave


SAMPLE_RATE = 44_100
DURATION = 10.0
BEAT = 0.5

NOTES = {
    "C3": 130.81, "D3": 146.83, "E3": 164.81, "F3": 174.61,
    "G3": 196.00, "A3": 220.00, "B3": 246.94,
    "C4": 261.63, "D4": 293.66, "E4": 329.63, "F4": 349.23,
    "G4": 392.00, "A4": 440.00, "B4": 493.88,
    "C5": 523.25, "D5": 587.33, "E5": 659.25, "G5": 783.99,
}

TRACKS = (
    (
        "morning_light.wav",
        ("C4", "E4", "G4", "C5", "G4", "E4", "D4", "G4",
         "E4", "G4", "C5", "E5", "D5", "B4", "G4", "D4",
         "F4", "A4", "G4", "C5"),
        (("C3", "E3", "G3"), ("F3", "A3", "C4"),
         ("G3", "B3", "D4"), ("C3", "E3", "G3")),
        0.20,
    ),
    (
        "coastal_breeze.wav",
        ("A4", "E4", "G4", "C5", "B4", "G4", "E4", "D4",
         "E4", "A4", "C5", "E5", "D5", "C5", "A4", "G4",
         "E4", "G4", "A4", "E5"),
        (("A3", "C4", "E4"), ("F3", "A3", "C4"),
         ("C3", "E3", "G3"), ("G3", "B3", "D4")),
        -0.18,
    ),
    (
        "starlit_home.wav",
        ("F4", "A4", "C5", "A4", "G4", "E4", "F4", "C4",
         "D4", "F4", "A4", "C5", "B4", "G4", "E4", "D4",
         "C4", "E4", "G4", "C5"),
        (("F3", "A3", "C4"), ("D3", "F3", "A3"),
         ("G3", "B3", "D4"), ("C3", "E3", "G3")),
        0.06,
    ),
)


def envelope(local_time: float, length: float, attack: float, release: float) -> float:
    return min(1.0, local_time / attack, max(0.0, (length - local_time) / release))


def synthesize(melody, chords, pan_bias: float) -> array:
    pcm = array("h")
    total_samples = int(SAMPLE_RATE * DURATION)
    chord_length = DURATION / len(chords)

    for sample in range(total_samples):
        t = sample / SAMPLE_RATE
        beat_index = min(int(t / BEAT), len(melody) - 1)
        beat_time = t - beat_index * BEAT
        melody_frequency = NOTES[melody[beat_index]]
        melody_envelope = envelope(beat_time, BEAT, 0.035, 0.10)
        lead = melody_envelope * (
            0.42 * sin(2 * pi * melody_frequency * beat_time)
            + 0.10 * sin(2 * pi * melody_frequency * 2 * beat_time)
            + 0.035 * sin(2 * pi * melody_frequency * 3 * beat_time)
        )

        chord_index = min(int(t / chord_length), len(chords) - 1)
        chord_time = t - chord_index * chord_length
        pad_envelope = envelope(chord_time, chord_length, 0.18, 0.24)
        pad = sum(
            0.075 * sin(2 * pi * NOTES[note] * t + voice * 0.7)
            for voice, note in enumerate(chords[chord_index])
        ) * pad_envelope

        bass_frequency = NOTES[chords[chord_index][0]] / 2.0
        bass_beat = t % 1.0
        bass = 0.16 * sin(2 * pi * bass_frequency * bass_beat) * exp(-3.4 * bass_beat)

        kick_time = t % 1.0
        kick = 0.06 * sin(2 * pi * (68 - 28 * kick_time) * kick_time) * exp(-12 * kick_time)
        shimmer = 0.018 * sin(2 * pi * 1760 * t) * (0.5 + 0.5 * sin(2 * pi * 0.25 * t))

        mix = lead + pad + bass + kick + shimmer
        moving_pan = max(-0.55, min(0.55, pan_bias + 0.24 * sin(2 * pi * 0.10 * t)))
        left = mix * (0.86 - moving_pan * 0.24)
        right = mix * (0.86 + moving_pan * 0.24)
        fade = min(1.0, t / 0.12, (DURATION - t) / 0.35)
        left = max(-0.95, min(0.95, left * fade))
        right = max(-0.95, min(0.95, right * fade))
        pcm.append(int(left * 32767))
        pcm.append(int(right * 32767))

    return pcm


def main() -> None:
    output_dir = Path(__file__).resolve().parents[1] / "music"
    output_dir.mkdir(exist_ok=True)
    for filename, melody, chords, pan_bias in TRACKS:
        output_path = output_dir / filename
        pcm = synthesize(melody, chords, pan_bias)
        with wave.open(str(output_path), "wb") as wav_file:
            wav_file.setnchannels(2)
            wav_file.setsampwidth(2)
            wav_file.setframerate(SAMPLE_RATE)
            wav_file.writeframes(pcm.tobytes())
        print(f"generated {output_path.name}: {DURATION:.1f}s, stereo, 44.1kHz, PCM16")


if __name__ == "__main__":
    main()
