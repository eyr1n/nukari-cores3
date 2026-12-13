#include "Speech.h"

#include <cmath>
#include <utility>

#include <AIVoiceClient.h>
#include <ArduinoJson.h>
#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorWAV.h>
#include <M5Unified.h>

#include "secrets.h"

namespace {

constexpr char AIVOICE_VOICE[] = "yukari_emo_48";
constexpr uint32_t SAMPLE_RATE = 24000;
constexpr size_t BUFFER_SIZE = 2 * SAMPLE_RATE * sizeof(int16_t);
constexpr uint32_t SILENCE_MS = 100;

} // namespace

Speech::Speech() : output_(&M5.Speaker) {}

void Speech::begin() {
  output_.setup();
  output_.setMonitor(
      [](void *arg, const int16_t *stereo, size_t frames) {
        auto &rms = static_cast<Speech *>(arg)->rms_;
        if (frames == 0) {
          rms = 0.0f;
          return;
        }
        float sum = 0.0f;
        for (size_t i = 0; i < frames; ++i) {
          const float sample = stereo[i * 2];
          sum += sample * sample;
        }
        rms = std::sqrt(sum / frames);
      },
      this);
  buffer_ = static_cast<uint8_t *>(ps_malloc(BUFFER_SIZE));
}

std::unique_ptr<AudioFileSource> Speech::synthesize(const char *text, float joy, float anger, float sorrow) {
  JsonDocument request;
  request["text"] = text;
  request["voice"] = AIVOICE_VOICE;
  request["sample_rate"] = SAMPLE_RATE;
  JsonObject style_color = request["parameters"]["style_color"].to<JsonObject>();
  style_color["J"] = joy;
  style_color["A"] = anger;
  style_color["S"] = sorrow;

  AIVoiceClient aivoice(CF_ACCESS_CLIENT_ID, CF_ACCESS_CLIENT_SECRET);
  auto source = aivoice.synthesize(request);
  if (!source) {
    return nullptr;
  }
  return std::move(*source);
}

void Speech::play(std::unique_ptr<AudioFileSource> source) {
  AudioFileSourceBuffer buffered_source(source.get(), buffer_, BUFFER_SIZE);
  AudioGeneratorWAV wav;
  if (!wav.begin(&buffered_source, &output_)) {
    return;
  }
  int16_t silence[2] = {0, 0};
  for (uint32_t i = 0; i < SAMPLE_RATE * SILENCE_MS / 1000; ++i) {
    while (!output_.ConsumeSample(silence)) {
    }
  }
  while (wav.loop()) {
  }
}

float Speech::getRMS() const { return rms_; }
