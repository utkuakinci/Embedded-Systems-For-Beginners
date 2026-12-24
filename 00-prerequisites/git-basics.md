# Git Basics

Git records every change you make to your files, so you can review history, undo mistakes, and work with others. In firmware this matters even more than usual: a one-character change can stop a board from starting, and you want a quick way back to the version that worked.

## Topics Covered

- Installing and configuring Git
- Repositories and commits
- Viewing history and undoing changes
- Branches and merging
- Pushing to and cloning from GitHub
- What to ignore in a firmware project

## In Simple Terms

Git is a **save-game system** for your project. A **commit** is a save point with a note, and a **branch** is a separate save slot where you can try something risky. **Push** uploads your saves to GitHub, and **clone** downloads a project together with all of its save points.

**Example:** your LED blinks, so you commit. If your next change stops it blinking, you go back to the save point instead of guessing what broke.

---

## Installing and Configuring Git

| System | How to install |
|--------|----------------|
| Windows | Download the installer from [git-scm.com](https://git-scm.com) and use the **Git Bash** terminal it adds |
| Ubuntu / Debian | `sudo apt install git` |
| macOS | `xcode-select --install` |

The commands in this lesson work in Git Bash, Linux, and macOS terminals. The `$` marks the start of a command; don't type it.

```bash
$ git --version
git version 2.43.0
```

Your version number will probably differ. Next, tell Git who you are. This name and email are stored in every commit, and they become public if you push to a public repository:

```bash
$ git config --global user.name "Your Name"
$ git config --global user.email "you@example.com"
$ git config --global init.defaultBranch main
```

---

## Key Concepts

| Term | Meaning |
|------|---------|
| **Repository (repo)** | A project folder whose history Git tracks. It contains a hidden `.git` folder |
| **Commit** | A snapshot of your files, with a message describing the change |
| **Branch** | An independent line of development |
| **Remote** | A copy of the repository stored elsewhere, e.g. on GitHub |

A change passes through these places on its way to GitHub:

```mermaid
flowchart LR
    WD["Working directory<br/>(files you edit)"] -- "git add" --> ST["Staging area<br/>(next commit)"]
    ST -- "git commit" --> RE["Repository<br/>(history)"]
    RE -- "git push" --> GH[("GitHub")]
    GH -- "git pull" --> WD
```

The **staging area** lets you choose what goes into the next save point. If you fixed a bug and also renamed a variable, you can save them as two separate commits.

---

## Your First Commit

Create a project folder with one small file. The file only holds a setting for now; you will write a real blink program in [Module 03](../03-toolchain-and-setup/first-led.md).

```bash
$ mkdir blinky
$ cd blinky
$ git init
Initialized empty Git repository in /home/you/blinky/.git/

$ echo "#define BLINK_DELAY_MS 500" > main.c
```

Ask Git what has changed. This is the command you will use most:

```bash
$ git status
On branch main

No commits yet

Untracked files:
  (use "git add <file>..." to include in what will be committed)
        main.c

nothing added to commit but untracked files present (use "git add" to track)
```

Stage the file and commit it:

```bash
$ git add main.c
$ git commit -m "Add blink delay setting"
[main (root-commit) 63f27e1] Add blink delay setting
 1 file changed, 1 insertion(+)
 create mode 100644 main.c
```

`63f27e1` is the start of the commit's unique ID. Yours will be different.

### Writing good commits

- **One change per commit.** "Add debounce to button" is easy to undo. "Various changes" is not.
- **Use the imperative mood:** `Fix UART baud rate`, not `fixed stuff`.
- **Commit when it works.** A save point is most useful when you know the board was running correctly.

---

## Seeing and Undoing Changes

Open `main.c` in an editor, change `500` to `100`, and save. Then look at the difference:

```bash
$ git diff
diff --git a/main.c b/main.c
index eb1e011..dbf28ff 100644
--- a/main.c
+++ b/main.c
@@ -1 +1 @@
-#define BLINK_DELAY_MS 500
+#define BLINK_DELAY_MS 100
```

Lines starting with `-` were removed, and lines starting with `+` were added. When code "suddenly" stops working, `git diff` is the first place to look: it shows exactly what is different from the last save point.

Throw the change away and return to the last commit:

```bash
$ git restore main.c
$ cat main.c
#define BLINK_DELAY_MS 500
```

> ⚠️ `git restore main.c` permanently discards the uncommitted changes in that file.

Choose the undo command by how far the change has already travelled:

| Situation | Command |
|-----------|---------|
| Edited, not staged | `git restore main.c` |
| Staged by mistake (keep the edit) | `git restore --staged main.c` |
| Already committed | `git revert <commit>` |

`git revert` doesn't erase anything. It adds a **new** commit that does the opposite of the old one, so it is safe even for commits you have already pushed.

---

## Branches and Merging

A branch lets you experiment while `main` keeps the version that works.

```bash
$ git switch -c feat/fast-blink
Switched to a new branch 'feat/fast-blink'
```

Change `500` to `100` again, then commit. The `-a` option stages every file Git already tracks, so you can skip `git add`:

```bash
$ git commit -am "Blink faster"
[feat/fast-blink 463a95d] Blink faster
 1 file changed, 1 insertion(+), 1 deletion(-)
```

Go back to `main`. The old value is back, because your change lives on the other branch:

```bash
$ git switch main
Switched to branch 'main'
$ cat main.c
#define BLINK_DELAY_MS 500
```

Happy with the experiment? Bring it into `main` and delete the branch:

```bash
$ git merge feat/fast-blink
Updating 63f27e1..463a95d
Fast-forward
 main.c | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)

$ git branch -d feat/fast-blink
Deleted branch feat/fast-blink (was 463a95d).

$ git log --oneline
463a95d Blink faster
63f27e1 Add blink delay setting
```

### Merge conflicts

If two branches change the same line, Git can't know which version you want. It stops and marks the place:

```text
<<<<<<< HEAD
#define BLINK_DELAY_MS 250
=======
#define BLINK_DELAY_MS 1000
>>>>>>> feat/slow
```

The upper part is your current branch, and the lower part is the branch you are merging. Edit the file so that only the correct version remains, delete the three marker lines, and finish the merge:

```bash
$ git add main.c
$ git commit -m "Merge feat/slow"
```

> 💡 Want to back out instead? `git merge --abort` returns you to the state before the merge.

---

## Working with GitHub

### Downloading a project

`git clone` downloads a repository with its full history. Try it with this guide:

```bash
$ git clone --recurse-submodules https://github.com/utkuakinci/Embedded-Systems-For-Beginners.git
$ cd Embedded-Systems-For-Beginners
```

`--recurse-submodules` also downloads the **submodules**: other repositories that this one includes at a fixed version. Here, that is the FreeRTOS kernel for [module 10](../10-rtos/README.md). If you cloned without it, fetch them afterwards with `git submodule update --init`.

### Publishing your own project

Create an **empty** repository on GitHub (no README, no license), then connect your local one to it:

```bash
$ git remote add origin https://github.com/YOUR-USERNAME/blinky.git
$ git push -u origin main
```

`origin` is the usual name for the main remote. The `-u` option links your branch to the one on GitHub, so from now on these are enough:

```bash
$ git push    # Upload your new commits
$ git pull    # Download and merge new commits
```

In shared projects, you push a branch and open a **Pull Request**, so that others can review the change before it reaches `main`. [CONTRIBUTING.md](../CONTRIBUTING.md) describes the workflow used in this repository.

> ⚠️ Never commit passwords, such as Wi-Fi credentials or API keys. Deleting them in a later commit doesn't help: they stay in the history.

---

## What to Ignore in a Firmware Project

Building firmware creates many files. They can be rebuilt at any time, they change with every build, and they make the history hard to read. List them in a file called `.gitignore` in the root of your repository:

```gitignore
# Build folders
Debug/
Release/
build/

# Compiler and linker output
*.o
*.d
*.elf
*.bin
*.hex
*.map
```

| Commit these | Ignore these |
|--------------|--------------|
| Source files (`.c`, `.h`, `.cpp`, `.s`) | Object files (`.o`) |
| Linker scripts (`.ld`) | Firmware files (`.elf`, `.bin`, `.hex`) |
| CubeMX configuration (`.ioc`) | Map files (`.map`) |
| IDE project files (`.project`, `.cproject`) | Build folders (`Debug/`, `Release/`) |

Ask Git which rule ignores a file:

```bash
$ git check-ignore -v Debug/blinky.elf
.gitignore:2:Debug/     Debug/blinky.elf
```

This means line 2 of `.gitignore` (`Debug/`) matches the file.

---

## Common Mistakes

| Symptom | Cause and fix |
|---------|---------------|
| `fatal: not a git repository` | You are in the wrong folder. `cd` into the project first |
| `Author identity unknown` | Name and email aren't set. Run the two `git config` commands above |
| `nothing to commit, working tree clean` | The file isn't saved in your editor, or it is already committed |
| A file in `.gitignore` is still tracked | It was committed before the rule existed. Run `git rm --cached <file>`, then commit |
| `git push` is rejected with `fetch first` | GitHub has commits you don't have. Run `git pull`, then push again |

---

## Try It Yourself

1. Follow this lesson with your own `blinky` folder until `git log --oneline` shows two commits.
2. Undo the commit "Blink faster" with `git revert`. How many commits does the log show now? Which value is in `main.c`?
3. Cause a merge conflict on purpose: change the delay to different values on two branches, merge them, and resolve the conflict.
4. Add the `.gitignore` from above. Create a `Debug` folder with a file inside, and check that `git status` doesn't list it.
5. Publish `blinky` on GitHub, and look at your commits in the browser.

---

[⬆️ Prerequisites](README.md) | [Next: C Basics for Embedded](c-basics.md) ➡️
