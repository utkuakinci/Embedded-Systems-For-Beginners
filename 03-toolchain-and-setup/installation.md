# Installing the Tools

Before you can write a single line for the board, your computer needs a few programs: one to configure the chip, one to edit, build, and debug your code, and one to talk to the board over USB. This lesson installs them and checks that your computer can see the Nucleo board, before any of your own code is involved.

## Topics Covered

- STM32CubeIDE and STM32CubeMX
- The Arm GCC compiler
- ST-LINK drivers
- A serial terminal
- Checking the connection to the board

## In Simple Terms

Setting up the tools is **equipping a workshop** before the first job: a workbench (the editor), a machine that shapes the parts (the compiler), and a delivery route for the result (the **ST-LINK**). You do it once, and checking every tool now saves searching for faults later.

**Example:** you plug in the Nucleo board, and your computer detects its built-in ST-LINK. The delivery route works before you have written any code.

---

## Hardware Needed

| Part | Notes |
|------|-------|
| Nucleo-F446RE | |
| USB cable, Type-A (or USB-C) to **Mini-B** | Must be a data cable. Some cheap cables only carry power |
| A computer | Windows, Linux, or macOS |

---

## The Tools at a Glance

| Tool | What it does | Required? |
|------|--------------|-----------|
| **STM32CubeMX** | Configures pins and clocks graphically, and generates the startup code and HAL setup | Yes |
| **STM32CubeIDE** | Editor, compiler, and debugger in one program. It includes the **Arm GCC** compiler, so you don't install that separately | Yes |
| **ST-LINK driver** | Lets Windows talk to the ST-LINK on the board | Windows only |
| **STM32CubeProgrammer** | Flashes firmware files and reads the chip's memory, with a window and from the command line | Recommended |
| **Serial terminal** | Shows text that the board sends over USB, starting in the UART lessons | Later |
| Arm GNU toolchain + `make` | Builds firmware from the command line, without the IDE | Optional |

All of ST's tools are free and come from [st.com](https://www.st.com). The website may ask you to sign in or enter an email address before a download starts.

> 💡 **CubeMX is a separate program.** Since STM32CubeIDE 2.0 (November 2025), CubeMX is no longer built into CubeIDE. You configure the chip in CubeMX, generate the code, and then open the result in CubeIDE. Older tutorials that click on an `.ioc` file inside CubeIDE show the earlier, combined version.

---

## Step 1: Install the ST-LINK Driver (Windows)

On Windows, install the driver **before** you plug in the board for the first time ([UM1724](https://www.st.com/resource/en/user_manual/um1724-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf), section 7.4.1).

- The CubeIDE and CubeProgrammer installers offer to install the ST-LINK driver. Accept it.
- It is also available on its own from st.com as **STSW-LINK009**.

If you plugged in the board first, Device Manager may list some of its parts as "Unknown". Install the driver, then choose **Update driver** for those devices.

On Linux, the installers include the USB permission rules (udev rules). Install them when asked, or the tools can only reach the board as root. On macOS, no driver is needed.

---

## Step 2: Install STM32CubeMX and STM32CubeIDE

1. Download and install **STM32CubeMX**.
2. Download and install **STM32CubeIDE**. Keep the default options, including the drivers.
3. Download and install **STM32CubeProgrammer**.
4. Start CubeIDE once. It asks for a **workspace**: the folder where your projects will live. Choose a path without spaces or special characters, for example `C:\stm32\workspace` or `~/stm32/workspace`.

> ⚠️ Spaces and non-English letters in folder names (`Masaüstü`, `My Projects`) still cause strange build errors in some tools. A short, plain path avoids them.

> 💡 ST also offers **STM32CubeIDE for Visual Studio Code**, an extension for VS Code, and says that its future work will focus there. This guide uses the Eclipse-based CubeIDE, because its debugger is more complete today. The concepts are the same.

---

## Step 3: Check the Connection to the Board

Plug the board into your computer through the USB connector **CN1** on the ST-LINK part (the top part of the board). Then check each of these:

| Check | Expected result |
|-------|-----------------|
| **LD3** (PWR) | Red, on. The STM32 is powered |
| **LD1** (COM) | Red or blinking. It turns green while the computer talks to the ST-LINK |
| **LD2** (user LED) | Green, blinking. A demo program is already in flash at the factory. Press **B1** to change its speed |
| A new **USB drive** appears | The ST-LINK's mass storage interface. You can flash a `.bin` file by copying it there |
| **Device Manager** (Windows) | Under *Ports (COM & LPT)*: *STMicroelectronics STLink Virtual COM Port (COMx)* |
| `ls /dev/ttyACM*` (Linux) | `/dev/ttyACM0` |

Finally, check that the software can reach the chip itself:

1. Open **STM32CubeProgrammer**.
2. On the right, choose **ST-LINK**, then click **Connect**.
3. The log on the bottom shows details of the chip, including:
   - **Device ID:** `0x421`, the identifier of the STM32F446 (RM0390, section 33.6.1)
   - **Device name:** STM32F446xx
   - **Flash size:** 512 KBytes
4. The memory window shows the contents of flash, starting at `0x0800 0000`.

Click **Disconnect** when you are done: only one program can use the ST-LINK at a time.

If CubeProgrammer suggests a **firmware upgrade** for the ST-LINK, accept it. ST recommends keeping the ST-LINK firmware up to date (UM1724, section 7.4.2).

---

## Step 4: A Serial Terminal

The ST-LINK also acts as a USB-to-serial adapter: whatever the STM32 sends on USART2 appears on the virtual COM port. You will use it from the [UART lesson](../07-communication/uart.md) onwards. Any of these works:

| Terminal | Platforms |
|----------|-----------|
| The terminal built into CubeIDE (*Window → Show View → Terminal*) | All |
| [PuTTY](https://www.putty.org/) or [Tera Term](https://teratermproject.github.io/index-en.html) | Windows |
| `screen /dev/ttyACM0 115200` or `minicom` | Linux, macOS |

There is nothing to see yet. It is enough to know that the COM port exists.

---

## Optional: The Command-Line Tools

CubeIDE builds and flashes with one click, which is all you need for this guide. If you also want to build from a terminal, like the [bare-metal example](../examples/03-blink-bare-metal/README.md), install the **Arm GNU toolchain** and `make`:

| System | Command |
|--------|---------|
| Ubuntu / Debian / WSL | `sudo apt install gcc-arm-none-eabi make` |
| macOS (Homebrew) | `brew install --cask gcc-arm-embedded` |
| Windows | Easiest inside **WSL** (Windows Subsystem for Linux) with the Ubuntu command above. Alternatively, download the toolchain from [developer.arm.com](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) |

Check that it works:

```bash
arm-none-eabi-gcc --version
```

```text
arm-none-eabi-gcc (15:14.2.rel1-1) 14.2.1 20241119
```

Your version number will probably differ. Any recent version works.

The name tells you what the compiler produces: code for an **Arm** CPU, with **no** operating system (`none`), using the **embedded** application binary interface (`eabi`). Your computer's normal `gcc` produces programs for your computer, which the STM32 can't run.

> 💡 To flash from the command line, add the `bin` folder of STM32CubeProgrammer to your `PATH`. It contains `STM32_Programmer_CLI`.

---

## Common Mistakes

| Symptom | Cause |
|---------|-------|
| Nothing happens when the board is plugged in, no LED lights | Charge-only USB cable, or the cable isn't in CN1 |
| LD3 is on, but the computer doesn't see the board | Charge-only cable, or the ST-LINK driver is missing (Windows) |
| Device Manager shows "Unknown device" | The board was plugged in before the driver was installed. Update the driver for that device |
| CubeProgrammer: `No debug probe detected` | Another program (CubeIDE debugger, a second CubeProgrammer) is using the ST-LINK |
| CubeProgrammer: `No STM32 target found` | The two **CN2** jumpers aren't fitted, or the program on the chip disabled the debug pins (see [Flashing the Board](flashing.md#what-to-try-when-flashing-fails)) |
| CubeIDE can't open the `.ioc` file | Since CubeIDE 2.0, `.ioc` files are opened in the separate CubeMX program |
| Build errors that mention paths | Spaces or special characters in the workspace path |

---

## Try It Yourself

1. Install the tools and connect to the chip with CubeProgrammer. Write down the device ID and the flash size that it reports.
2. Which COM port number did your computer give the board? Unplug it and plug it into a different USB port: does the number change?
3. Watch LD1 while you click **Connect** and **Disconnect** in CubeProgrammer. Which colors do you see?
4. Press B1 a few times while the factory demo runs. What changes?
5. In CubeProgrammer, look at the first two 32-bit words at `0x0800 0000`. You will find out what they mean in [Startup Code & Linker Script](startup-and-linker-script.md).

---

[⬆️ Toolchain & Setup](README.md) | [Next: The Build Process](build-process.md) ➡️
