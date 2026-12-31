# Tuya Developer Platform to first spoken reply

Use this guide to connect one Taikongren V1.2 astronaut to your own Tuya agent through Smart Life.
The device uses Wi-Fi and Tuya Cloud for conversation. A computer is useful for commissioning.
The XiaoZhi gateway is outside this setup.

These are field notes from a paid **TuyaOpen AI License** order in December 2026.
The end-to-end conversation worked on a later development build. The public 0.5.0
snapshot still needs its own end-to-end test. Menu labels and licence options vary by account.

> [!WARNING]
> This experimental project does not replace all factory features.
> **Before any flash write, make two full reads of your own factory firmware and verify
> the size and matching SHA-256 hashes.** Follow the [backup and flash checklist](build.md#3-flash-device-owner-only).
> Restoration is unverified. Keep dumps, credentials, serial captures and licence downloads private.

## 1. Create a product

1. Register or sign in at the [Tuya Developer Platform](https://platform.tuya.com/).
   Use a workspace you control. Install Smart Life on the phone you will use for pairing.
2. Open **AI Product → Development → Create**. Select a category that supports AI agents
   and matches your intended users. Our prototype used an adult collectible category.
   Review the audience commitments before accepting them. If children are likely to use
   the device, review Tuya's **Toys for Kids & Teens** requirements first.
3. Choose **Custom Solution**, **TuyaOS** and **Wi-Fi + Bluetooth LE** where offered.
   Give the product a short display name and a model name. Check how the name fits on a phone.
4. Copy the **Product ID (PID)** from the product header. Use that same PID for the
   agent, licence pickup and local build. Each physical device gets its own UUID and AuthKey.

## 2. Define functions and bind an agent

Under **Function Definition**, check the data points (DPs) against your firmware.
The following is the schema used in the prototype. Keep any required template entries.

| ID | Identifier | Direction | Type |
|---|---|---|---|
| 1 | `switch` | Send and report | Boolean |
| 2 | `battery_percentage` | Report only | Integer 0–100 |
| 3 | `volume_set` | Send and report | Integer 0–100 |
| 4 | `charge_status` | Report only | Enum in order: `none`, `charging`, `charge_done` |
| 10 | `natural_language_Aitoy` | Send and report | Boolean |

For the first test, check **DP 3** in particular. The public snapshot handles volume
explicitly. A control on the panel or an echoed value alone does not prove that the
hardware acted on a command. Battery reporting came later. Leave optional advanced
services off for this first test.

1. In **Product AI Capabilities → Add Agent**, create an agent or select an existing one.
2. Choose a supported language and matching voice. For Dutch, adapt the
   [prompt template](../assets/agent/prompt-template.nl.md). For a fixed character,
   leave role switching and user-created roles disabled where available.
3. Publish the agent. Return to the product and verify the binding under **Product AI Capabilities**.
4. In **Device Interaction**, choose a compatible Smart Life panel. After pairing, verify
   the available controls from a regular user's account.

**Checkpoint:** binding the agent enabled **AI Agent Integration** in our pickup form.
Adding DP 10 alone did not do this.

## 3. Register firmware for the T5

Open **Hardware Development → Cloud Access Mode**. Choose **TuyaOS** (called
**TuyaOS AI** in the [TuyaOpen guide](https://tuyaopen.ai/docs/cloud/tuya-cloud/creating-new-product)).
Select **T5-E1-IPEX** and use **Add Custom Firmware** on the T5 module itself.

If you see a predefined module firmware with no production version and the only upload
buttons are under **Custom Other Chip**, check whether **MCU SDK** is selected.
That route assumes an external controller. Switch modes before uploading anything.

Our order required a firmware entry before pickup. We registered a generic bench build
from the [Ubuntu build instructions](build.md#1-build-on-ubuntu). If prompted, use the
matching version and files from one build.

| Platform field | File in `out/bringup/` |
|---|---|
| Production firmware | `*_QIO_*.bin` |
| User area firmware | `*_UA_*.bin` |
| Firmware update | `*_UG_*.bin` |

Save the entry and check the module and version displayed in the pickup form.
Keep OTA rules disabled. The offline bench image cannot hold a conversation.
Never distribute it as a production release or upload a factory dump.

## 4. Collect one licence

If you already have a valid **TuyaOpen** UUID and AuthKey for this product, skip to step 5.
Otherwise check the [licensing guide](https://tuyaopen.ai/pricing-guide) for available
developer licences or purchase a TuyaOpen AI licence. The following path covers a paid production order.

1. Go to **Purchase → Order → Purchase → Production Order**. Find your order and open
   **License Pickup List → Initiate Pickup List**.
2. Select your product. Verify the PID, T5 module and firmware version, then select
   **Confirm Info and Pick Up**. Compare **Advanced Features** on both sides.
3. Select **License List** as the delivery mode and request **one** licence.
   Check the PID again before submitting. If the mode is disabled, use **See Why**.
4. Reopen **License Pickup List**. **To Be Scheduled** means the request is pending.
   A progress bar of 1/2 means one of two licences has been requested. Avoid a duplicate request.
5. Once available, choose **Download Credential** and complete verification.
   Store the downloaded list securely. Locate the UUID and AuthKey for your device.
   A spreadsheet headed **DP ID** is a product function export.

### If pickup reports “Price difference in advanced features”

Our order showed **AI Agent Integration** on the left and a dash on the product side.
We returned to step 2, bound the agent to the target PID and reopened pickup.
Once the feature appeared on both sides, the request went through.
If the features already match and the error persists, contact Tuya with the order reference
and a redacted screenshot before buying another licence.

See [Tuya's production pickup procedure](https://developer.tuya.com/en/docs/iot/the-introduction-of-token-purchase-and-delivery?id=K9xr0vs7ikn6c).

## 5. Build, pair and listen

From the project directory, after SDK setup, create the local configuration once.
Preserve existing settings if the file already exists.

```bash
test -f app/config/local.config || cp app/config/local.config.example app/config/local.config
```

Set `CONFIG_TUYA_PRODUCT_ID="your_product_id"` to your PID in that file.
Run `scripts/build.sh minimal`. Follow the [flash checklist](build.md#3-flash-device-owner-only)
with the **minimal** build. Use a power adapter or charge-only cable for board power.
On our unit, a PC USB data cable interfered with startup.

1. Open UART0 at **115200 baud**, newline enabled. Disable terminal logging and command
   history before entering secrets. Run `auth-read` to check for an existing licence.
   If a licence is already present, verify its origin before changing it.
2. On an unauthorised device, enter `auth <uuid> <authkey>` locally with your own values.
   Restart after the success message. Run `net` and look for `unpaired`.
3. Enable Bluetooth on the phone, allow nearby-device access and add the device in
   Smart Life. Use a 2.4 GHz network. For this snapshot avoid double quotes and
   backslashes in the SSID and password. Wait for `net` to report `ready`.
4. Send this single line over UART0 to test the agent and speaker independently of the microphone.

```text
@PETRA {"op":"ask","id":"t1","text":"Wie ben jij?"}
```

Expect `ack`, text chunks, `done` and `ready`. Listen for the answer.
`spoken: true` alone cannot confirm audible playback. Then enter `talk` and speak
after the prompt. Test questions can appear in Smart Life's **Role Chat History**.
Use synthetic examples and keep personal information out of test runs.

If pairing stalls, check the [network states and troubleshooting steps](first-conversation.md#if-it-stops).
A BLE connection alone does not establish that Wi-Fi credentials reached the device.
Record the last state before retrying. Avoid erasing flash as a troubleshooting shortcut.
