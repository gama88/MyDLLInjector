<div align="center">
  <h1>🔧 Advanced DLL Injector v2.0</h1>
  <p>A powerful, feature-rich DLL injector for Windows (x86/x64)</p>

  <img src="https://img.shields.io/badge/platform-Windows-blue?style=for-the-badge&color=6C63FF" alt="Platform">
  <img src="https://img.shields.io/badge/language-C++-blue?style=for-the-badge&color=00D4AA" alt="Language">
  <img src="https://img.shields.io/badge/version-2.0-blue?style=for-the-badge&color=FF6B6B" alt="Version">
</div>

---

## ✨ Features

| Feature | Description |
|---------|-------------|
| 🎯 **Multiple Injection Methods** | CreateRemoteThread, NtCreateThreadEx, QueueUserAPC |
| 💻 **Command-Line Support** | Full CLI with arguments for automation |
| 🎨 **Interactive Mode** | User-friendly prompts with colored output |
| 📋 **Process Listing** | List all running processes with PIDs |
| 🔍 **Architecture Detection** | Automatic x86/x64 detection |
| 🥷 **Stealth Mode** | Option to keep memory allocated |
| ⚡ **Better Error Handling** | Detailed error messages with Windows error codes |

---

## 🚀 Injection Methods

### 1. CreateRemoteThread (Default)
The classic, reliable method. Works on most processes.

### 2. NtCreateThreadEx
Lower-level syscall, bypasses some security hooks.

### 3. QueueUserAPC
Stealthier approach, queues DLL loading to thread's APC queue.

---

## 📦 Installation

### Option 1: Build from Source
1. Open `Injector.sln` in Visual Studio 2022
2. Select configuration: `Release | x64` or `Release | x86`
3. Build the solution (Ctrl+Shift+B)

### Option 2: Download Release
Download the pre-built binaries from the Releases page.

---

## 🎮 Usage

### Interactive Mode
Simply run the executable without arguments:
```powershell
.\Injector.exe
```

### Command-Line Mode
```powershell
# Basic injection
.\Injector.exe -p notepad.exe -d C:\path\to\your.dll

# Using PID instead of process name
.\Injector.exe --pid 1234 --dll C:\path\to\your.dll

# Using NtCreateThreadEx method
.\Injector.exe -p target.exe -d C:\hook.dll -m 2

# Stealth mode (memory stays allocated)
.\Injector.exe -p target.exe -d C:\hook.dll -s

# List all running processes
.\Injector.exe -l
```

### Command-Line Options

| Option | Description |
|--------|-------------|
| `-p, --process <name>` | Target process name |
| `-i, --pid <id>` | Target process ID |
| `-d, --dll <path>` | Path to DLL to inject |
| `-m, --method <1-3>` | Injection method (1=CRT, 2=NTCTE, 3=APC) |
| `-l, --list` | List running processes |
| `-s, --stealth` | Stealth mode |
| `-h, --help` | Show help |

---

## ⚠️ Important Notes

- **Run as Administrator** for best results
- **Match architectures**: x64 injector → x64 process, x86 injector → x86 process
- **Antivirus**: May flag this as malicious (false positive for legitimate use)


---

## 🛠️ Troubleshooting

| Problem | Solution |
|---------|----------|
| "Process not found" | Use exact process name with .exe |
| "No access to process" | Run as Administrator |
| "Injection failed" | Check DLL architecture matches target |
| Antivirus blocking | Add exception or use stealth mode |

---

## 📜 Disclaimer

> This tool is provided **for educational and legitimate purposes only**.  
> The developer is **not responsible** for any misuse.  
> Always ensure you have permission to inject code into processes.

---

## 📄 License

MIT License - Feel free to use and modify!

---

<div align="center">
  <p>Made with ❤️ by <strong>gama88</strong></p>
</div>
