# Bootloaders

> 🚧 **Status:** Draft — content coming soon.

Update firmware without a debugger.

## Topics Covered

- The boot sequence and the BOOT0 pin
- The built-in ST bootloader
- Splitting flash into bootloader and application
- Jumping to the application
- Surviving a failed update

## In Simple Terms

A bootloader is the **doorman who arrives first**. Every morning they check whether a new cookbook has been delivered. If so, they replace the old one; if not, they just open the door to the kitchen. The doorman's own instructions are kept separately, so a bad delivery doesn't lock everyone out.

**Example:** hold the button during reset and your bootloader waits for new firmware over UART. Otherwise it starts the application.

---

⬅️ [Previous: Low-Power Modes](low-power.md) | [⬆️ Advanced Topics](README.md)
