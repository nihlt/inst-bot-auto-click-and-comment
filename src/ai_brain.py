import os
import time
import io
import json
from datetime import datetime
from PIL import Image
from google import genai
from google.genai import types

# file config
IMAGE_FILE = "current_post.bmp"
PROCESSING_FILE = "processing_post.bmp"
OUTPUT_FILE = "comment_output.txt"
LOGS_DIR = "logs"
HISTORY_FILE = os.path.join(LOGS_DIR, "history.json")
INDEX_FILE = os.path.join(LOGS_DIR, "index.html")

# ai prompt
PROMPT = """You are a regular, relatable girl scrolling through Instagram. I will provide you with an image (a screenshot of a post) and its caption. Your task is to write ONE natural, organic comment for this post.
Your strict rules:
Vibe check (critical): Analyze BOTH the image content and the text caption. If the context is sad, tragic, serious news, politics, or illness, you MUST be respectful and reserved. Use a simple, empathetic response (e.g., 'so sorry to hear this', 'sending love', 'omg 💔', or just '🙏🏻'). ABSOLUTELY NO slang, upbeat emojis, or words like 'slay', 'fire', or 'goals'.
Everyday posts (lifestyle, memes, selfies, food, travel): Be casual and relatable. Mix up your style. Sometimes leave a basic simple reaction ('wow 😍', '🔥', 'mood', 'so real'), and sometimes write one short, catchy sentence if there's something specific to hook onto (e.g., 'wait, where did you get that top?', 'me every monday basically', 'obsessed with this vibe').
Human mechanics: Type like a gen z/millennial on a phone. Use all lowercase letters. Do NOT put a period at the end of your comment. Do not try to sound poetic or AI-like.
The hidden goal: Write comments that make people think 'same' and like your comment. This builds natural curiosity so they visit your profile. NEVER use direct calls to action (no 'follow me', 'check my page', 'link in bio').
Return ONLY the comment text """

def setup_logs():
    """creates the logs directory and html interface if they don't exist."""
    if not os.path.exists(LOGS_DIR):
        os.makedirs(LOGS_DIR)
        
    if not os.path.exists(HISTORY_FILE):
        with open(HISTORY_FILE, "w", encoding="utf-8") as f:
            json.dump([], f)

    if not os.path.exists(INDEX_FILE):
        html_content = """<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>instagram ai logs</title>
    <style>
        body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; background: #121212; color: #fff; margin: 0; padding: 20px; }
        .container { max-width: 600px; margin: 0 auto; }
        .log-entry { background: #1e1e1e; border-radius: 12px; margin-bottom: 20px; padding: 15px; box-shadow: 0 4px 6px rgba(0,0,0,0.3); border: 1px solid #333; }
        img { max-width: 100%; border-radius: 8px; margin-bottom: 10px; display: block; border: 1px solid #444; }
        .comment { font-size: 16px; line-height: 1.4; }
        .timestamp { color: #888; font-size: 12px; text-align: right; margin-top: 10px; }
        h1 { text-align: center; color: #fff; border-bottom: 1px solid #333; padding-bottom: 15px; }
    </style>
</head>
<body>
    <div class="container">
        <h1>ai comments history</h1>
        <div id="feed">loading...</div>
    </div>

    <script>
        let previousData = '';

        async function fetchLogs() {
            try {
                // add timestamp to avoid browser caching
                const response = await fetch('history.json?t=' + new Date().getTime());
                const textData = await response.text();
                
                // if data hasn't changed, don't re-render
                if (textData === previousData) return;
                previousData = textData;

                const logs = JSON.parse(textData);
                const feed = document.getElementById('feed');
                
                if (logs.length === 0) {
                    feed.innerHTML = '<p style="text-align:center; color:#888;">history is empty. waiting for new posts...</p>';
                    return;
                }

                feed.innerHTML = '';
                logs.forEach(log => {
                    const entry = document.createElement('div');
                    entry.className = 'log-entry';
                    entry.innerHTML = `
                        <img src="${log.image}" alt="Post Image">
                        <div class="comment">${log.comment}</div>
                        <div class="timestamp">${log.timestamp}</div>
                    `;
                    feed.appendChild(entry);
                });
            } catch (error) {
                console.error("error loading logs:", error);
            }
        }

        // load immediately and update every 2 seconds
        fetchLogs();
        setInterval(fetchLogs, 2000);
    </script>
</body>
</html>"""
        with open(INDEX_FILE, "w", encoding="utf-8") as f:
            f.write(html_content)
        print(f"[logs] created web dashboard in {LOGS_DIR}")

def check_env():
    """checks if the api key is set."""
    if not os.environ.get("GEMINI_API_KEY"):
        print("[error] GEMINI_API_KEY not found.")
        print("please set the environment variable before running:")
        print("windows (cmd): set GEMINI_API_KEY=your_key")
        print("windows (ps):  $env:GEMINI_API_KEY=\"your_key\"")
        return False
    return True

def process_image(client):
    """sends the image to gemini and saves the result."""
    print(f"\n[ai] found new post: {IMAGE_FILE}")
    
    # 1. rename the file so c++ bot can take new screenshots immediately
    try:
        # if an old processing file is stuck, delete it
        if os.path.exists(PROCESSING_FILE):
            os.remove(PROCESSING_FILE)
            
        os.rename(IMAGE_FILE, PROCESSING_FILE)
        print(f"[ai] file intercepted: {PROCESSING_FILE}")
    except Exception as e:
        print(f"[ai] file access error: {e}")
        return

    # 2. send to gemini
    print("[ai] converting image to jpeg and sending to gemini...")
    try:
        # load local bmp file and convert it to jpeg in memory
        # (gemini api doesn't support raw image/bmp)
        with Image.open(PROCESSING_FILE) as img:
            rgb_img = img.convert("RGB")
            img_byte_arr = io.BytesIO()
            rgb_img.save(img_byte_arr, format='JPEG')
            image_data = img_byte_arr.getvalue()

        # use Part to pass jpeg bytes directly
        response = client.models.generate_content(
            model='gemini-2.5-flash',
            contents=[
                types.Part.from_bytes(data=image_data, mime_type='image/jpeg'),
                PROMPT
            ]
        )
        
        comment = response.text.strip()
        print(f"\n[ai] generated: \"{comment}\"\n")

        # 3. save text for c++ bot
        with open(OUTPUT_FILE, "w", encoding="utf-8") as f:
            f.write(comment)
        
        print(f"[ai] comment successfully saved to {OUTPUT_FILE}")

        # --- save history ---
        timestamp_str = datetime.now().strftime("%Y%m%d_%H%M%S")
        log_image_name = f"post_{timestamp_str}.jpg"
        log_image_path = os.path.join(LOGS_DIR, log_image_name)
        
        # save image to archive (we already have jpeg bytes in memory)
        with open(log_image_path, "wb") as f:
            f.write(image_data)
            
        # update history.json
        try:
            with open(HISTORY_FILE, "r", encoding="utf-8") as f:
                history = json.load(f)
        except (FileNotFoundError, json.JSONDecodeError):
            history = []
            
        # add new entry to the very beginning (index 0)
        history.insert(0, {
            "image": log_image_name,
            "comment": comment,
            "timestamp": datetime.now().strftime("%Y-%m-%d %H:%M:%S")
        })
        
        with open(HISTORY_FILE, "w", encoding="utf-8") as f:
            json.dump(history, f, ensure_ascii=False, indent=2)

    except Exception as e:
        print(f"[ai] generation error: {e}")
    finally:
        # 4. clean up temporary bmp
        if os.path.exists(PROCESSING_FILE):
            os.remove(PROCESSING_FILE)
            print("[ai] temp image file deleted (copy saved to logs).")

def main():
    print("--- instagram bot ai bridge ---")
    
    if not check_env():
        return

    setup_logs()

    client = genai.Client()
    print("[ai] successfully connected to google genai.")
    print(f"[ai] waiting for file '{IMAGE_FILE}'...\n")

    try:
        while True:
            if os.path.exists(IMAGE_FILE):
                # give c++ a fraction of a second to finish saving the file (BitBlt + Save)
                time.sleep(0.1) 
                process_image(client)
                print(f"\n[ai] waiting again for '{IMAGE_FILE}'...\n")
            
            # sleep to avoid loading cpu in idle loop
            time.sleep(1)
            
    except KeyboardInterrupt:
        print("\n[ai] ai bridge stopped by user.")

if __name__ == "__main__":
    main()
