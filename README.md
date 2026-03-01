# Smart Insta Bot

An automated Instagram bot powered by C++ (WinAPI) for human-like interaction and Google's Gemini 2.5 Flash AI for generating contextual, organic comments.

## Demo
[LINK to youtube](https://www.youtube.com/watch?v=JLGfmmE8D3U)

## Features
- **Computer Vision:** Employs template matching to identify UI elements across various screen sizes.
- **Human-Like Interaction:** Uses bezier curves for mouse movements, variable typing speeds, and randomized behaviors to avoid bot detection.
- **AI Integration:** Takes screenshots of posts and uses the Gemini API to analyze context and write relevant, relatable comments.
- **Web Dashboard:** Hosts a local dashboard that updates in real-time, displaying the bot's commentary history.
- **Safety Mechanisms:** Includes idle timeouts, emergency pause functionalities, and user confirmation steps for initial targeting.

## Prerequisites
- Windows OS (relies on WinAPI for input simulation and screen capture).
- MinGW / GCC (for compiling C++).
- Python 3.8+ with the `google-genai` and `Pillow` libraries.
- A valid Google Gemini API Key.

## Setup
1. Clone the repository.
2. Ensure you have the required Python libraries installed:
   ```bash
   pip install google-genai Pillow
   ```
3. Set your Google Gemini API key as an environment variable:
   - CMD: `set GEMINI_API_KEY=your_key`
   - PowerShell: `$env:GEMINI_API_KEY="your_key"`

## Usage
Run the provided batch script to compile the C++ source and launch all necessary components:

```bash
start_all.bat
```

### Controls
- **Emergency Pause / Resume:** Press `~`
- **Skip Target:** Press `S` to skip the AI comment generation and force the bot to keep scrolling.

## Disclaimer
This tool is for educational purposes only. Automated botting may violate Instagram's Terms of Service. Use at your own risk.
