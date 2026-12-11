# VOV1 reboot on 1.1.9

Matched released ELF SHA256 028e6033c87fa52bda5a4b181a7230608672c61c41559df19cc07766a29cefec. GNU addr2line decoded the addresses from the robot log.

| PC | Function | Location |
| --- | --- | --- |
| 0x421f6b3d | OpusResampler::GetOutputSamples | opus_resampler.cc:33 |
| 0x4200c519 | AudioService::PushMediaPcm | audio_service.cc:271 |
| 0x4202062c | Application::AddAudioData | application.cc:1081 |
| 0x420131b5 | Esp32Radio::PlayRadioStream | esp32_radio.cc:574 |
| 0x42013446 | Radio worker lambda | esp32_radio.cc:254 |
| 0x421c2b41 | execute_native_thread_routine | thread.cc:104 |
| 0x420087dc | pthread_task_func | pthread.c:241 |

The AAC decoder produced 48 kHz mono PCM. The log shows resampler initialization failed, then the media caller stored the rate and computed output samples with the failed resampler. The crash occurred inside that computation. The allocation or library error responsible for initialization failure was not exposed by the 1.1.9 log.

1.2.0 uses bounded fixed-point area conversion in the media path, retaining 24 kHz I2S and preserving sample phase between frames. No resampler handle is allocated. Invalid rates and oversized PCM fail before division. Media parks the native conversation transport and the power timer does not disable its I2S output. Any remaining physical audio dropouts require board testing.

The AFE callback could previously block the fetch task for 250 ms while MIC feed delivered a frame every 32 ms. The send path now drops and counts a frame immediately when the downstream queue is full. This removes one demonstrated backpressure path. It does not establish that every hardware AFE overflow came from that path.

Lightweight removes the radio source and keeps the 1.2.0 checked PCM conversion and AFE downstream backpressure fix for music/conversation.
