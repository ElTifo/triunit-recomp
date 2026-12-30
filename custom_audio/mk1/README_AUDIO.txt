Remastered music slots for this game (optional, your own files)

Find the music to replace
  Run MK1 Remastered, reach the scene you want and exit normally.
  Open logs/temporaria-8/ULTIMA-SESSAO.txt from the project root.
  In the session folder it names, open summary.json and find music_events.
  The last 64 music requests include the audio time in ms, the selector
  (command) and slot. Requests appear even if no user files are present.
  Audio time can move back when you load a saved state.
  For example, command 19 selects music-01, normally music-01.wav.
  Look up that slot under music_slots for the effective file and status.
  The table uses confirmed selectors. A selector can occur in multiple scenes.

Slots (sound-board music selector; loops unless noted)
  music-01.wav  selector 19 (plays once)
  music-02.wav  selector 20
  music-03.wav  selector 1
  music-04.wav  selector 3
  music-05.wav  selector 7
  music-06.wav  selector 13
  music-07.wav  selector 25
  music-08.wav  selector 27
  music-09.wav  selector 10
  music-10.wav  selector 21
  music-11.wav  selector 6
  music-12.wav  selector 2
  music-13.wav  selector 31

Check or import (Python 3.12+, from the project root)
  python tools/setup/music.py mk1
  python tools/setup/music.py mk1 --import music-01 "my track.mp3"
  python tools/setup/music.py mk1 --import music-03 "my track.ogg" --ffmpeg "C:\Tools\ffmpeg.exe"
  The first command reports every slot as usable, missing or rejected.
  Import uses a local FFmpeg on PATH or at --ffmpeg for MP3, Ogg Vorbis
  or WAV conversion. A compatible WAV needs no converter. You can also
  put compatible WAV files directly in custom_audio/mk1/.
  Import follows the file name and playback settings in slots.json.
  It never overwrites an existing file. Move an unwanted file aside first.
  If slots share a file, adding it affects all of them. Relaunch to hear it.

Format
  RIFF/WAVE, PCM 16-bit little-endian, 48000 Hz, mono or stereo.
  The game rejects damaged files, linked paths and unsupported formats.

Fallback
  A missing or unreadable slot plays the arcade's original music for its selector.
  The Arcade Original edition never reads this folder.

slots.json (optional, same folder; times in seconds)
  {"slots": {"music-03": {"file": "music-03.wav", "begin": 0, "end": 60,
                          "loop": true, "loop_begin": 12, "loop_end": 60, "gain_db": 0}}}
  file        another file name in this folder (no paths); default <slot>.wav
  begin/end   part of the file that plays; default the whole file
  loop        repeat after the end; default as listed above
  loop_begin  start and end of the repeated part; default begin and end
  loop_end
  gain_db     -60 to +24; default 0
  An invalid slots.json is ignored; an invalid entry leaves only its slot on the original music.

Included thunder in Remastered
  abismo.wav  lightning over the bridge
  The game reads this WAV directly from this folder. No slots.json entry is needed.
  Without the file, the lightning still appears.
