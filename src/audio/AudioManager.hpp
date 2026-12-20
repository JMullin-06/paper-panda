#pragma once
#include "audio/Sfx.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace pp {

// Small software mixer on one SDL3 audio stream: up to 32 sound-effect voices
// (with pitch variation) and two crossfading, looping music voices, driven by
// master / music / sfx volumes. Everything is optional: if anything fails the
// game runs silent. play/playMusic/etc. are called from the game thread only.
class AudioManager {
public:
  AudioManager() = default;
  ~AudioManager() { shutdown(); }
  AudioManager(const AudioManager&) = delete;
  AudioManager& operator=(const AudioManager&) = delete;

  // Loads the sound table and opens the default output. Never throws; returns
  // false (and stays silent) on failure.
  bool init(const std::filesystem::path& soundsFile);
  void shutdown();  // idempotent; must run before SDL_Quit
  bool available() const { return stream_ != nullptr; }

  void setVolumes(float master, float music, float sfx);  // each 0..1
  void play(Sfx sfx);
  // Crossfades to the track; does nothing if it is already the current one.
  // An unknown id fades the music out (and warns once).
  void playMusic(const std::string& id, float fadeSeconds = 1.f);
  void stopMusic(float fadeSeconds = 1.f);
  void setDucked(bool ducked);  // quieter music (pause, death, dialogs)

private:
  static constexpr int kRate = 44100;
  static constexpr std::size_t kVoices = 32;

  struct Clip {
    std::vector<float> samples;  // mono, kRate
  };
  struct SoundDef {
    std::shared_ptr<Clip> clip;
    float volume = 1.f;
    float pitchVariance = 0.f;
    float cooldownMs = 0.f;
    Uint64 lastPlayed = 0;
  };
  struct SfxVoice {
    const Clip* clip = nullptr;
    double pos = 0.0;
    float step = 1.f;
    float gain = 0.f;
    std::uint64_t order = 0;
  };
  struct MusicVoice {
    const Clip* clip = nullptr;
    std::size_t pos = 0;
    float gain = 0.f;
    float target = 0.f;
    float rate = 1.f;  // gain change per second
  };

  static void SDLCALL streamCallback(void* user, SDL_AudioStream* stream, int additional, int total);
  void mix(SDL_AudioStream* stream, int bytes);
  std::shared_ptr<Clip> loadClip(const std::filesystem::path& path) const;

  SDL_AudioStream* stream_ = nullptr;
  bool audioSubsystem_ = false;

  // Game thread only.
  std::array<SoundDef, kSfxCount> sounds_{};
  std::unordered_map<std::string, std::shared_ptr<Clip>> music_;
  std::unordered_set<std::string> warned_;
  std::string musicId_;
  std::mt19937 rng_{0xA0D10u};

  // Shared with the audio thread.
  std::mutex mutex_;
  std::array<SfxVoice, kVoices> voices_{};
  std::array<MusicVoice, 2> musicVoices_{};
  float master_ = 0.8f, musicVol_ = 0.8f, sfxVol_ = 0.8f;
  float duckTarget_ = 1.f, duckCurrent_ = 1.f;
  std::uint64_t playCounter_ = 0;
  std::vector<float> scratch_;
};

}  // namespace pp