#pragma once

#include "notifications/AudioDataAvailableNotification.h"

#include <Poco/Logger.h>
#include <Poco/NObserver.h>

#include <Poco/Util/Subsystem.h>
#include <Poco/Util/AbstractConfiguration.h>

#include <atomic>
#include <memory>

class AudioCaptureImpl;

/**
 * @brief Audio capturing proxy class/subsystem.
 *
 * Creates the OS-specific audio recording class and forwards the necessary calls to it.
 */
class AudioCapture : public Poco::Util::Subsystem
{
public:
    using AudioDeviceMap = std::map<int, std::string>;

    const char* name() const override;

    void initialize(Poco::Util::Application& app) override;

    void uninitialize() override;

    /**
     * @brief Switches to the next available audio recording device.
     */
    void NextAudioDevice();

    /**
     * @brief Activates the audio device with the given idnex for recording.
     * @param index The index, as listed by @a AudioDeviceList()
     */
    void AudioDeviceIndex(int index);

    /**
     * @brief Returns the currently used Audio device index.
     * @return The index of the current audio device, as listed by @a AudioDeviceList()
     */
    int AudioDeviceIndex() const;

    /**
     * @brief Retrieves the current audio device name.
     * @return The name of the currently selected audio recording device.
     */
    std::string AudioDeviceName() const;

    /**
     * @brief Returns a list of currently available audio devices.
     * @return A map with device index/name pairs.
     */
    AudioDeviceMap AudioDeviceList();

    /**
     * @brief Asks the capture client to fill projectM's audio buffer for the next frame.
     */
    void FillBuffer();

    /**
     * @brief Returns the current audio peak level (0.0-1.0) for display.
     * @return The peak level of the most recent audio buffer, or -1.0 if no audio data has been received yet.
     */
    float CurrentAudioLevel() const;

protected:
    /**
     * @brief Updates the current audio peak level from incoming capture data.
     */
    void AudioDataAvailableNotificationHandler(const Poco::AutoPtr<AudioDataAvailableNotification>& notification);
    /**
     * @brief Prints a list of available audio devices on standard output if requested by the user.
     * @param deviceList The list of available audio devices.
     */
    void PrintDeviceList(const AudioDeviceMap&  deviceList) const;

    /**
     * @brief Returns the index of the initial audio device that should be used.
     *
     * Tries to find a device name or index specified in the user configuration and returns
     * it if either was found and is inside the device list.
     *
     * If none was found, it returns -1, which delegates default device selection to the capture API
     * implementation.
     *
     * @param deviceList The list of available audio devices.
     * @return A device index from -1 to the number of available devices minus one.
     */
    int GetInitialAudioDeviceIndex(const AudioDeviceMap& deviceList);

    Poco::AutoPtr<Poco::Util::AbstractConfiguration> _config; //!< View of the "audio" configuration subkey.

    AudioCaptureImpl* _impl{}; //!< The OS-specific capture implementation.

    std::atomic<float> _currentAudioLevel{-1.0f}; //!< Peak level of the most recent audio buffer, or -1.0 if none was received yet.

    Poco::NObserver<AudioCapture, AudioDataAvailableNotification> _audioDataAvailableNotificationObserver{
        *this, &AudioCapture::AudioDataAvailableNotificationHandler}; //!< Receives captured audio buffers to compute the peak level.

    Poco::Logger& _logger{ Poco::Logger::get("AudioCapture") }; //!< The class logger.
};
