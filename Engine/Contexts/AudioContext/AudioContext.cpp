#include "AudioContext.h"

AudioContext::AudioContext(AudioSystem* audio) :
	audio_(audio){
}

void AudioContext::SoundLoad(const wchar_t* filename) {
	audio_->SoundLoad(filename);
}

void AudioContext::SoundPlay(const wchar_t* filename, bool isLoop, float volume, float speed) {
	audio_->SoundPlay(filename, isLoop, volume, speed);
}

void AudioContext::SetVolume(const wchar_t* filename, float volume) {
	audio_->SetVolume(filename, volume);
}

void AudioContext::SoundStop(const wchar_t* filename) {
	audio_->SoundStop(filename);
}

void AudioContext::SoundUnload(const wchar_t* filename) {
	audio_->SoundUnload(filename);
}