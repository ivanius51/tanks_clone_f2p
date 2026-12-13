#include "platform/cocos/CocosAudioOutput.h"

#include <vector>

#include "audio/include/AudioEngine.h"

namespace game::view::cocos
{

CocosAudioOutput::~CocosAudioOutput()
{
	cocos2d::experimental::AudioEngine::end();
}

void CocosAudioOutput::Play(const std::string& InPath, const float InVolume)
{
	cocos2d::experimental::AudioEngine::play2d(InPath, false, InVolume);
}

void CocosAudioOutput::StopAll()
{
	cocos2d::experimental::AudioEngine::stopAll();
}

void CocosAudioOutput::Preload(const std::string& InPath, const TFunction<void(bool)>& InDone)
{
	cocos2d::experimental::AudioEngine::preload(InPath, InDone ? InDone : [](bool) {});
}

void CocosAudioOutput::Unload(const std::string& InPath)
{
	cocos2d::experimental::AudioEngine::uncache(InPath);
}

int CocosAudioOutput::PlayLoop(const std::string& InPath, const float InVolume)
{
	return cocos2d::experimental::AudioEngine::play2d(InPath, true, InVolume);
}

void CocosAudioOutput::SetLoopVolume(const int InId, const float InVolume)
{
	cocos2d::experimental::AudioEngine::setVolume(InId, InVolume);
}

void CocosAudioOutput::StopLoop(const int InId)
{
	cocos2d::experimental::AudioEngine::stop(InId);
}

TArray<std::string> CocosAudioOutput::GetDevices() const
{
	const std::vector<std::string> Devices{ cocos2d::experimental::AudioEngine::getOutputDevices() };
	return TArray<std::string>(Devices.begin(), Devices.end());
}

void CocosAudioOutput::SetDevice(const std::string& InName)
{
	cocos2d::experimental::AudioEngine::setOutputDevice(InName);
}

std::string CocosAudioOutput::GetOpenedDevice() const
{
	cocos2d::experimental::AudioEngine::lazyInit();
	return cocos2d::experimental::AudioEngine::getOpenedOutputDevice();
}

} // namespace game::view::cocos
