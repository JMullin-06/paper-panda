#include "audio/AudioManager.hpp"

#include "platform/Platform.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

namespace pp {

using json = nlohmann::json;

namespace {
void warn(const std::string& msg) { std::fprintf(stderr, "audio: %s\n", msg.c_str()); }
// A machine without sound output is supported, so this is not an error. It goes to stdout because
// the browser build reports everything on stderr with console.error.
void silent(const std::string& why) {
  std::fprintf(stdout, "audio: %s; running without sound\n", why.c_str());
}
}  // namespace

std::shared_ptr<AudioManager::Clip> AudioManager::loadClip(const std::filesystem::path& path) const {
  SDL_AudioSpec src{};
  Uint8* data = nullptr;
  Uint32 len = 0;
  if (!SDL_LoadWAV(path.string().c_str(), &src, &data, &len)) {
    warn("cannot load '" + path.string() + "': " + SDL_GetError());
    return nullptr;
  }
  // Everything is converted once, at load time, to mono float at the output rate.
  const SDL_AudioSpec dst{SDL_AUDIO_F32, 1, kRate};
  Uint8* out = nullptr;
  int outLen = 0;
  const bool ok = SDL_ConvertAudioSamples(&src, data, static_cast<int>(len), &dst, &out, &outLen);
  SDL_free(data);
  if (!ok) {
    warn("cannot convert '" + path.string() + "': " + SDL_GetError());
    return nullptr;
  }
  auto clip = std::make_shared<Clip>();
  const float* f = reinterpret_cast<const float*>(out);
  clip->samples.assign(f, f + outLen / static_cast<int>(sizeof(float)));
  SDL_free(out);
  if (clip->samples.size() < 2) {
    warn("'" + path.string() + "' is empty");
    return nullptr;
  }
  return clip;
}

bool AudioManager::init(const std::filesystem::path& soundsFile) {
  shutdown();
  try {
    std::ifstream in(soundsFile);
    if (!in) {
      warn("cannot open '" + soundsFile.string() + "'; running without sound");
      return false;
    }
    const json root = json::parse(in);

    const json sounds = root.value("sounds", json::object());
    for (const auto& [key, s] : sounds.items()) {
      std::size_t idx = kSfxCount;
      for (std::size_t i = 0; i < kSfxCount; ++i) {
        if (key == kSfxIds[i]) idx = i;
      }
      if (idx == kSfxCount) {
        warn("sounds.json has unknown sound '" + key + "'; ignoring");
        continue;
      }
      const std::string file = s.value("file", std::string{});
      if (file.empty()) continue;
      SoundDef def;
      def.volume = std::clamp(s.value("volume", 1.f), 0.f, 2.f);
      def.pitchVariance = std::clamp(s.value("pitchVariance", 0.f), 0.f, 0.5f);
      def.cooldownMs = std::max(0.f, s.value("cooldown", 0.f)) * 1000.f;
      def.clip = loadClip(file);
      sounds_[idx] = std::move(def);
    }
    for (std::size_t i = 0; i < kSfxCount; ++i) {
      if (!sounds_[i].clip) warn(std::string("no sound for '") + kSfxIds[i] + "'");
    }

    const json music = root.value("music", json::object());
    for (const auto& [id, path] : music.items()) music_[id] = loadClip(path.get<std::string>());
  } catch (const std::exception& e) {
    warn(soundsFile.string() + ": " + e.what() + "; running without sound");
    sounds_ = {};
    music_.clear();
    return false;
  }

  if (!platform::audioUsable()) {
    silent("no audio output is available");
    return false;
  }
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    silent(std::string("audio subsystem failed: ") + SDL_GetError());
    return false;
  }
  audioSubsystem_ = true;

  const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kRate};
  stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                      &AudioManager::streamCallback, this);
  if (!stream_) {
    silent(std::string("cannot open the audio device: ") + SDL_GetError());
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    audioSubsystem_ = false;
    return false;
  }
  scratch_.reserve(8192);  // avoid allocating on the audio thread
  SDL_ResumeAudioStreamDevice(stream_);
  return true;
}

void AudioManager::shutdown() {
  if (stream_) {
    SDL_DestroyAudioStream(stream_);  // also closes the device it opened; waits out the callback
    stream_ = nullptr;
  }
  if (audioSubsystem_) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    audioSubsystem_ = false;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  voices_ = {};
  musicVoices_ = {};
}

void AudioManager::setVolumes(float master, float music, float sfx) {
  std::lock_guard<std::mutex> lock(mutex_);
  master_ = std::clamp(master, 0.f, 1.f);
  musicVol_ = std::clamp(music, 0.f, 1.f);
  sfxVol_ = std::clamp(sfx, 0.f, 1.f);
}

void AudioManager::setDucked(bool ducked) {
  std::lock_guard<std::mutex> lock(mutex_);
  duckTarget_ = ducked ? 0.35f : 1.f;
}

void AudioManager::play(Sfx sfx) {
  if (!stream_) return;
  SoundDef& def = sounds_[static_cast<std::size_t>(sfx)];
  if (!def.clip) return;

  const Uint64 now = SDL_GetTicks();
  if (def.cooldownMs > 0.f && def.lastPlayed != 0 &&
      static_cast<float>(now - def.lastPlayed) < def.cooldownMs) {
    return;
  }
  def.lastPlayed = now;

  float step = 1.f;
  if (def.pitchVariance > 0.f) {
    std::uniform_real_distribution<float> jitter(-def.pitchVariance, def.pitchVariance);
    step += jitter(rng_);
  }

  std::lock_guard<std::mutex> lock(mutex_);
  SfxVoice* slot = nullptr;
  for (SfxVoice& v : voices_) {
    if (!v.clip) {
      slot = &v;
      break;
    }
  }
  if (!slot) {  // all busy: steal the oldest
    slot = &*std::min_element(voices_.begin(), voices_.end(),
                              [](const SfxVoice& a, const SfxVoice& b) { return a.order < b.order; });
  }
  *slot = SfxVoice{def.clip.get(), 0.0, step, def.volume, ++playCounter_};
}

void AudioManager::playMusic(const std::string& id, float fadeSeconds) {
  if (!stream_ || id == musicId_) return;
  const auto it = music_.find(id);
  const Clip* clip = (it != music_.end() && it->second) ? it->second.get() : nullptr;
  if (!clip && warned_.insert(id).second) warn("no music track '" + id + "'");
  musicId_ = id;

  const float rate = 1.f / std::max(fadeSeconds, 0.01f);
  std::lock_guard<std::mutex> lock(mutex_);
  for (MusicVoice& m : musicVoices_) {  // fade out whatever is playing
    if (m.clip) {
      m.target = 0.f;
      m.rate = rate;
    }
  }
  if (!clip) return;
  for (MusicVoice& m : musicVoices_) {
    if (!m.clip) {
      m = MusicVoice{clip, 0, 0.f, 1.f, rate};
      return;
    }
  }
  // Both slots busy (rapid switching): replace the quieter one.
  MusicVoice& quiet = musicVoices_[0].gain < musicVoices_[1].gain ? musicVoices_[0] : musicVoices_[1];
  quiet = MusicVoice{clip, 0, 0.f, 1.f, rate};
}

void AudioManager::stopMusic(float fadeSeconds) {
  if (!stream_) return;
  musicId_.clear();
  const float rate = 1.f / std::max(fadeSeconds, 0.01f);
  std::lock_guard<std::mutex> lock(mutex_);
  for (MusicVoice& m : musicVoices_) {
    if (m.clip) {
      m.target = 0.f;
      m.rate = rate;
    }
  }
}

void SDLCALL AudioManager::streamCallback(void* user, SDL_AudioStream* stream, int additional,
                                          int /*total*/) {
  if (additional > 0) static_cast<AudioManager*>(user)->mix(stream, additional);
}

void AudioManager::mix(SDL_AudioStream* stream, int bytes) {
  const int frames = bytes / static_cast<int>(sizeof(float) * 2);
  if (frames <= 0) return;

  std::lock_guard<std::mutex> lock(mutex_);
  scratch_.assign(static_cast<std::size_t>(frames) * 2, 0.f);
  float* out = scratch_.data();

  const float sfxGain = master_ * sfxVol_;
  for (SfxVoice& v : voices_) {
    if (!v.clip) continue;
    const std::vector<float>& s = v.clip->samples;
    const double last = static_cast<double>(s.size() - 1);
    for (int i = 0; i < frames; ++i) {
      if (v.pos >= last) {
        v.clip = nullptr;  // finished
        break;
      }
      const std::size_t i0 = static_cast<std::size_t>(v.pos);
      const float frac = static_cast<float>(v.pos - static_cast<double>(i0));
      const float g = (s[i0] + (s[i0 + 1] - s[i0]) * frac) * v.gain * sfxGain;
      out[2 * i] += g;
      out[2 * i + 1] += g;
      v.pos += static_cast<double>(v.step);
    }
  }

  // Ease the duck once per block (about 150 ms time constant).
  const float blockSec = static_cast<float>(frames) / static_cast<float>(kRate);
  duckCurrent_ += (duckTarget_ - duckCurrent_) * (1.f - std::exp(-blockSec / 0.15f));
  const float musicGain = master_ * musicVol_ * duckCurrent_;
  const float dt = 1.f / static_cast<float>(kRate);

  for (MusicVoice& m : musicVoices_) {
    if (!m.clip) continue;
    const std::vector<float>& s = m.clip->samples;
    for (int i = 0; i < frames; ++i) {
      if (m.gain != m.target) {
        const float d = m.rate * dt;
        m.gain = m.gain < m.target ? std::min(m.target, m.gain + d) : std::max(m.target, m.gain - d);
      }
      const float g = s[m.pos] * m.gain * musicGain;
      out[2 * i] += g;
      out[2 * i + 1] += g;
      if (++m.pos >= s.size()) m.pos = 0;  // loop
    }
    if (m.target <= 0.f && m.gain <= 0.f) m.clip = nullptr;  // fully faded out
  }

  for (int i = 0; i < frames * 2; ++i) out[i] = std::clamp(out[i], -1.f, 1.f);
  SDL_PutAudioStreamData(stream, out, frames * 2 * static_cast<int>(sizeof(float)));
}

}  // namespace pp