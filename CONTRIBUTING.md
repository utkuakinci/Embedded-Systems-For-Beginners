# Contributing to Embedded-Systems-For-Beginners

Thank you for taking the time to contribute! 🎉

This repository aims to be a beginner-friendly, hands-on guide to embedded systems. Fixing typos, improving explanations, adding code examples, and reporting issues are all welcome.

---

## 🛠️ How Can You Contribute?

### 1. Reporting Issues
If you find an error in a lesson, a broken code example, or a wrong wiring table:
1. Check the [Issues](../../issues) tab to see if it has already been reported.
2. If not, open a new issue. Include your board, your toolchain version, and the steps to reproduce the problem.

### 2. Improving Lessons
- Fix typos and awkward phrasing.
- Clarify difficult concepts.
- Add diagrams, wiring tables, or expected output.
- Write content for lessons marked **🚧 Draft**.

### 3. Adding Code Examples & Projects
- Keep each example small and focused on one idea.
- Comment the parts that touch hardware, such as registers, pins, and interrupts.
- Build the code and test it on real hardware. If you couldn't test it, say so in the Pull Request.

---

## 🚀 Workflow

1. **Fork** the repository and **clone** your fork:
   ```bash
   git clone --recurse-submodules https://github.com/YOUR-USERNAME/Embedded-Systems-For-Beginners.git
   cd Embedded-Systems-For-Beginners
   ```
   `--recurse-submodules` also fetches the FreeRTOS kernel used by the module 10 examples.
2. **Create a branch** with a prefix such as `docs/`, `fix/`, `feat/`, or `chore/`:
   ```bash
   git checkout -b docs/pwm-lesson
   ```
3. **Make your changes**, following the [lesson structure](#-lesson-structure) below.
4. **Commit** with a clear message in the imperative mood:
   ```bash
   git add .
   git commit -m "Write PWM lesson"
   ```
5. **Push** your branch and **open a Pull Request** against `main`. Describe what you changed and why.

---

## 📝 Lesson Structure

Every lesson follows this structure:

```markdown
# Lesson Title

Short introduction: what this lesson covers and why it matters.

## Topics Covered
- Topic one
- Topic two

## In Simple Terms
An everyday analogy for the main idea, followed by a one-line **Example:**
that connects the analogy to something the reader does in this lesson.

---

## Hardware Needed
Parts list. Leave this section out if the lesson needs no hardware.

## Wiring
Pin-to-pin table, plus any voltage or current warnings.
Leave this section out if there is nothing to connect.

## <Content sections>
Explanations, code, and expected output.

## Common Mistakes
A table of symptoms and causes.

## Try It Yourself
A few small exercises for the reader.

---

⬅️ [Previous: ...](previous.md) | [⬆️ Module](README.md) | [Next: ...](next.md) ➡️
```

### Writing "In Simple Terms"

**Every lesson must have this section.** It explains the idea through something from daily life before any technical detail appears. For example, in a lesson about interrupts:

> ## In Simple Terms
>
> An interrupt is a **doorbell**. Without one, you would have to walk to the door every minute to check whether someone is there (**polling**). With a doorbell, you get on with your work, and when it rings you pause, answer the door, and continue where you left off.
>
> **Example:** the main loop keeps blinking an LED. Pressing the button "rings the bell": the interrupt handler runs briefly, and then the blinking continues.

- Use a situation everyone knows, such as a kitchen, a post office, or a doorbell.
- Keep it to one or two short paragraphs. It should make sense to someone who hasn't read the rest of the lesson.
- Put the key words of the analogy in **bold**, and link each technical term to its everyday counterpart.
- Always end with an **Example:** taken from the lesson's own code or circuit.
- Stay consistent: if a related lesson already uses an analogy, build on it instead of inventing a new one.
- Make sure the analogy isn't misleading. If it breaks down at an important point, say so.

### General Guidelines

- Write in **English** and keep the tone friendly.
- Show the **expected result** after each step: serial output, LED behavior, or a measured signal.
- Use fenced code blocks with a language tag (`c`, `cpp`, `bash`, `text`).
- Draw diagrams with **Mermaid** where possible.
- Warn about anything that can damage a board or hurt the reader, using a `> ⚠️` note.
- Keep the navigation links at the bottom of each page working.
- When a lesson is complete, remove its `🚧 Status: Draft` banner.

---

## ✅ Pull Request Checklist

- [ ] The lesson has an **In Simple Terms** section with an **Example:**.
- [ ] The code builds and was tested on hardware, or the PR says it wasn't.
- [ ] Wiring tables match the pins used in the code.
- [ ] Links between pages work.
- [ ] The PR focuses on a single topic or lesson.

---

## 💬 Code of Conduct

Be respectful and constructive. Everyone here is learning, so questions are always welcome.
