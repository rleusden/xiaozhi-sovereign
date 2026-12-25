# DoBi interaction · experimental firmware

This separate ESP-IDF project shares the [hardware test](../hardware-test/) codec, pin map and early power latch. Keep both directories side by side. No gateway, cloud speech or automatic recording is used.

| State | Both eyes |
|---|---|
| Setup or no station IP | Blue, 250 ms on and 250 ms off |
| Station has an IP | Solid blue, even if the gateway is down |
| Microphone capture | Red |
| Local playback | Green, then restore current network status |

Viewed from the front, the right eye uses pixels 0 and 1, the left 2 and 3. All four pixels refresh together. Audio takes priority over network indication.

## Local Maarten recordings

Put the following files in this project's audio directory before building. Use uncompressed mono PCM16 WAV, 24000 Hz, up to 10 seconds per file.

| File | Text |
|---|---|
| audio/greeting.wav | Hallo, ik ben Handige Harry, jouw virtuele maatje. |
| audio/wifi.wav | Configureer de WiFi |

Run the build again after changing either recording. The packer embeds PCM in flash and playback uses 480-sample blocks. Missing files produce a serial message only. The recordings are ignored by Git. Keep built images private as they contain the voice.

## Build and test

From the repository root, mount the parent directory so the shared files are available.

```sh
cd DoBi-sovereign
sudo docker run --rm -v "$PWD:/project" -w /project/interaction espressif/idf:v6.1 sh build-verified.sh
```

This changes the factory partition size. Use the complete interaction/build/merged-binary.bin at offset 0 on the experimental unit only, after the [backup and recovery checks](../hardware-test/README.md). Do not use the small hardware-test app partition for this build.

1. Open the USB Serial/JTAG console. Check two synchronized blue flashes per second. Release the power key after startup or press briefly. Expect the Wi-Fi prompt once. The key must be observed down for at least 30 ms by the application. A press released before application startup is not detectable.
2. Type w, then the SSID and Enter, then a WPA2 passphrase (8–63 bytes) and Enter. Use a private terminal without logging or local echo. ESC cancels setup. Credentials are in RAM only. Reconfigure after reboot. The device retries connection after disconnect.
3. Check steady blue after DHCP. Press and release GPIO20 once. Expect the greeting, green while playing, then blue. The h command repeats the same selection.
4. Type m to capture and discard three seconds of microphone samples locally. Check both eyes are red during capture.
5. Turn off the access point. Check blue blinking resumes and the next press selects the offline message.

Audio operations block the diagnostic loop. Key presses during playback may be missed. No long-press shutdown, provisioning portal or gateway conversation is implemented here.

Host regression test from this directory:

```sh
g++ -std=c++17 tests/behavior.cc -o /tmp/dobi-eyes && /tmp/dobi-eyes
```
