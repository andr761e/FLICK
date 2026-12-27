# Sound and menu radio

The game uses 68 selected Sound Lab recordings alongside procedural launch,
rim, navigation, turn and result cues. The radio and replay music are separate.
Own-turn and team pings keep their original recipient rules.

## Sound Lab

The game loads `Content/Audio/FLICK.sfx` once per process. Commit that file
with any changes to the edits. Unreal stages it as UFS in packaged games.
Only the offline bake needs Python, NumPy and the original WAV folders
under `Deliverables/SoundLab`. Those source folders are excluded from Git.
Keep them with your art sources. The game build needs none of those inputs.

- Run `python Tools/Bake-FlickSoundBank.py --check` to reproduce and byte-check the bank in memory.
- Edit `PICKS` or the cuts in that script, then run it without `--check` to update the bank. Restart the game to hear changes.
- The 84 mono 48 kHz PCM clips include 16 separate lead-ins. In the VeryVerbose LogFlick output the hundreds digit identifies P, A, B, T, S, K or U in that order. The last two digits match the Sound Lab number. Add 1000 for a lead-in. For example, 1202 is the upward motor and 202 is the raised lock.

### In-game checks

| Action | Expected sound |
| --- | --- |
| Brush a puck and then hit it head-on | The hard hit is brighter, louder and longer. Different shells mix once. Two identical shells use one sample. |
| Toggle a barrier | Switch tick on activation, motor during travel, lock on reaching the end. A board reset is silent. |
| Play BOB | Standard puck impacts, cushioned rail contact and a brass pocket cue on confirmed capture. |
| Preview a trail, then select None | Speed controls pitch and gain. Up to six moving pucks sustain a trail. No separate glide is present. |
| Preview spawns | The charge ends with a landing on the replicated arrival clock. Basic Drop has just the landing. Synchronized copies share a voice. |
| Preview Phase Collapse | Suction follows the inward motion. The outward burst starts when the visual effect releases at 460 ms. |
| Fill a matchmaking lobby | Both teams get one double pulse at roster lock. |
| Finish a match | The winning team gets the trophy cue. A new career challenge award plays the token. The rank seal lands on the badge reveal for a promotion. |

## Mix and controls

Settings > Audio keeps Master, Physics Effects, Interface and Music as the
main controls. The three Puck Effects sliders scale Physics Effects. Their
80% defaults give trails +7 dB, spawns +4.9 dB and knockouts +4.5 dB
relative to the initial Sound Lab mix. Each switch remembers its slider
position when muted. Active trails fade out on mute.

The Arena and Menus & Alerts sections control independent groups. For
example, mute Knockouts to silence the cosmetic burst while keeping Ring
Outs and BOB Pockets. Turn Changes controls the table cue, while Your Turn
controls the local reminder. Round & Match Results covers the victory sound.
Stream Safe > Mute All Music covers the menu radio and replay bed.

`FlickSoundMix` applies preferences locally during playback. The
`FLICK.AudioEnabled` and `FLICK.CosmeticVolume` sections in GameUserSettings.ini
persist independently of the gameplay and cosmetic loadout.

The home screen and Sound settings show the radio's title, progress and
Previous / Pause / Next controls. Pause preserves the current position and is
remembered as a radio preference. Music fades away when entering gameplay,
including match pause/settings, and resumes when returning to the frontend.
It does not compete with final replays or the winning showcase. After fading
out, the radio releases its procedural voice. Returning to the menu creates a
fresh voice from the cached PCM at the saved song position; it does not rely on
Unreal keeping a silent/paused procedural buffer alive throughout a match.

The menu rotates through Slipstream, Daybreak, Switchback and Hotwire.
Each file in Content/Audio/Radio is the raw interleaved stereo PCM16 payload
of the matching 48 kHz WAV under Deliverables/FLICK-Radio.

## Implementation and tuning

- `FlickSoundBank` reads the staged data and shapes contacts using normal impulse and mass.
- `FlickAudioDirector` owns playback, spatialization, local mix and voice cleanup.
  Frequent contacts use unreliable multicast. The match-found pulse uses a short-lived
  replicated timestamp so the last player to join hears it too. Visual transitions drive local movement, cosmetic and latch sounds.
- `FlickSoundSynthesis` generates remaining procedural cues and fallback sounds.
- `FlickRadioPlaylist` loads one recording at a time on a worker thread.
- `FlickMenuRadioComponent` caches only the current track (about 33 MiB),
  queues up to five seconds of audio at a time and fades on transitions.
  On travel the component releases the cache and audio voice.

Gameplay cue duration, pitch, volume and spatial attenuation remain easy to tune
in the director. Music has a conservative 45% default volume. No physics values,
colliders, puck stats or timing rules are changed.

Procedural one-shots and replay beds have explicitly owned, finite audio voices.
Unreal's streaming wave queues otherwise output silence indefinitely after their
PCM drains, consuming mixer channels. The director stops/destroys each voice after
its pitch-adjusted duration plus a short mixer tail, preserves physical voices
while gameplay is paused, and releases all voices on travel. No rolling cache
retains finished one-shot waves. Network cues carry the synthesis seed, so local
UI activity cannot change how the same event sounds on different peers. Replay
music uses a fixed seed independent of prior effects.

## Review

Run the `FLICK.Audio` group with an audio device enabled. CueCoverage checks
the bank, clip continuity and contact curves. Events checks synchronized
landings, impacts, lock timing, Phase Collapse, match confirmation and the
24-puck trail budget. VoiceLifecycle covers the mixer cleanup rules. Run
`FLICK.Match.TeamPings` separately to verify recipient rules.

Add `-FlickExportSoundReview` to export procedural review WAVs and radio tracks
to `Saved/AudioReview`. These dry exports omit the Sound Lab mix.
Listening in-game remains the final check for subjective mix and musical taste.
For a real-device radio/UI check, run
`Tools/Capture-FlickUI.ps1 -Screen Home -EnableAudio -CaptureDelaySeconds 15`.
Ordinary captures remain silent. Successful audio startup logs `MENU_RADIO_STARTED`.
