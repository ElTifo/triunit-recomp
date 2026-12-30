Remastered music slots for this game (optional, your own files)

Find the music to replace
  Run MK2 Remastered, reach the scene you want and exit normally.
  Before the next launch, open this file from the project root
  build/native/mk2-native-v1/product/logs/native-experiment-latest.log
  Search for music_events near the end. The last 64 music requests include
  the audio time in ms, sound command and slot. Requests appear even if no
  user files are present. For example, commands 5 and 6 both select music-02,
  normally music-02.wav. Look up music_slots for the effective file and status.
  Audio time can move back when you load a saved state.
  The table uses confirmed commands. A command can occur in multiple scenes.

Slots
  music-01.wav  sound commands 1, 2, 3, 4
  music-02.wav  sound commands 5, 6
  music-03.wav  sound commands 9, 10
  music-04.wav  sound commands 13, 14
  music-05.wav  sound commands 17, 18
  music-06.wav  sound commands 21, 22
  music-07.wav  sound commands 25, 26
  music-08.wav  sound commands 66, 61

Check or import (Python 3.12+, from the project root)
  python tools/setup/music.py mk2
  python tools/setup/music.py mk2 --import music-01 "my track.mp3"
  python tools/setup/music.py mk2 --import music-02 "my track.ogg" --ffmpeg "C:\Tools\ffmpeg.exe"
  The first command reports every slot as usable, missing or rejected.
  Import uses a local FFmpeg on PATH or at --ffmpeg for MP3, Ogg Vorbis
  or WAV conversion. A compatible WAV needs no converter. You can also
  put compatible WAV files directly in custom_audio/mk2/.
  Import follows the file name and playback settings in slots.json.
  It never overwrites an existing file. Move an unwanted file aside first.
  If slots share a file, adding it affects all of them. Relaunch to hear it.

Format
  RIFF/WAVE, PCM 16-bit little-endian, 48000 Hz, mono or stereo.
  The game rejects damaged files, linked paths and unsupported formats.

Fallback
  A missing or unreadable slot plays the arcade's original music for its commands.
  The Arcade Original edition never reads this folder.

slots.json (optional, same folder; times in seconds)
  {"slots": {"music-01": {"file": "music-01.wav", "begin": 0, "end": 60,
                          "loop": true, "loop_begin": 12, "loop_end": 60, "gain_db": 0}}}
  file        another file name in this folder (no paths); default <slot>.wav
  begin/end   part of the file that plays; default the whole file
  loop        repeat after the end; default true
  loop_begin  start and end of the repeated part; default begin and end
  loop_end
  gain_db     -60 to +24; default 0
  Every command of a slot starts at the slot's begin.
  An invalid slots.json is ignored; an invalid entry leaves only its slot on the original music.

Included thunder in Remastered
  abismo.wav  lightning in the tower
  mata.wav    lightning in the forest
  The game reads these WAVs directly from this folder. No slots.json entry is needed.
  Without a file, the corresponding lightning still appears.
