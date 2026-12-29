"""
mission_control.py — מרכז הבקרה של קפסולת הנחיתה

מה הוא עושה:
  1. מתחבר לארדואינו בכבל USB או ב-Bluetooth (HC-05).
  2. מצייר גרף חי של החיים והחום, ומסמן כל תקלה.
  3. מקשיב למיקרופון של המחשב ומזהה את הפקודה הקולית.
     זה החישוב שהארדואינו לא יכול לעשות לבד.
  4. שומר יומן של כל משימה בתיקייה logs.

הפעלה:
  python mission_control.py               (מוצא את החיבור לבד)
  python mission_control.py --port COM6
  python mission_control.py --no-voice    (בלי מיקרופון)

בחלון הגרף, מקש v מאשר את הפקודה הקולית ידנית. גיבוי להצגה!
"""
import argparse
import csv
import difflib
import queue
import threading
import time
from datetime import datetime
from pathlib import Path

import serial
from serial.tools import list_ports

BAUD = 9600
LISTEN_SECONDS = 5       # כמה זמן לחכות שיתחילו לדבר
MATCH_LEVEL = 0.7        # כמה דומה צריך להיות מה שנשמע (0 עד 1)


class Mission:
    """כל מה שידוע על המשימה הנוכחית, לפי ההודעות מהארדואינו."""

    def __init__(self):
        self.reset(0)

    def reset(self, length):
        self.start = time.time()
        self.length = length          # אורך המשימה בשניות
        self.running = False
        self.times, self.hp, self.heat = [], [], []
        self.last_heat = 20
        self.events = []              # (זמן, "FAULT"/"FIXED", שם)
        self.active = []              # תקלות פעילות עכשיו
        self.result = "Waiting for launch"

    def now(self):
        return time.time() - self.start

    def handle(self, line):
        """מעדכן את המצב לפי שורה אחת. מחזיר מילה אם צריך להקשיב לה."""
        name, _, value = line.partition(":")
        if name == "START" and value.isdigit():
            self.reset(int(value))
            self.running = True
            self.result = "In flight"
        elif name == "IDLE":
            self.running = False
            self.active = []
            self.result = "Waiting for launch"
        elif name == "HP" and value.isdigit() and self.running:
            self.times.append(self.now())
            self.hp.append(int(value))
            self.heat.append(self.last_heat)
        elif name == "HEAT" and value.isdigit():
            self.last_heat = int(value)
            if self.heat:
                self.heat[-1] = self.last_heat
        elif name == "FAULT" and self.running:
            self.active.append(value)
            self.events.append((self.now(), "FAULT", value))
        elif name == "FIXED" and self.running:
            if value in self.active:
                self.active.remove(value)
            self.events.append((self.now(), "FIXED", value))
        elif name == "CARD":
            self.events.append((self.now(), "CARD", "+30%"))
        elif name == "LANDED":
            self.finish(f"LANDED with {value}% HP")
        elif name == "CRASH":
            self.finish("CRASHED")
        elif name == "OPEN":
            self.result = "HATCH OPEN - mission complete!"
        elif name == "VOICE?":
            return value
        return None

    def finish(self, result):
        self.running = False
        self.active = []
        self.result = result


def find_port():
    """מחפש את הארדואינו. אם לא ברור איזה חיבור, מבקש לבחור."""
    ports = list(list_ports.comports())
    arduino = [p for p in ports
               if "arduino" in (p.description or "").lower() or "CH340" in (p.description or "")]
    if len(arduino) == 1:
        return arduino[0].device
    print("Ports found:")
    for p in ports:
        print(f"  {p.device}  {p.description}")
    raise SystemExit("Run again with --port, for example: --port COM6")


def words_match(wanted, heard_options):
    """האם אחת האפשרויות שנשמעו דומה מספיק למילה המבוקשת?"""
    for heard in heard_options:
        for word in heard.upper().split():
            if difflib.SequenceMatcher(None, wanted, word).ratio() >= MATCH_LEVEL:
                return True
    return False


class VoiceListener(threading.Thread):
    """מקשיב ברקע, כדי שהגרף לא ייתקע בזמן ההקשבה."""

    def __init__(self, send):
        super().__init__(daemon=True)
        import speech_recognition as sr      # רק אם באמת משתמשים בקול
        self.sr = sr
        self.recognizer = sr.Recognizer()
        self.requests = queue.Queue()
        self.send = send
        self.still_needed = lambda: True

    def run(self):
        sr = self.sr
        while True:
            wanted = self.requests.get()
            if not self.still_needed():
                continue
            heard = []
            try:
                with sr.Microphone() as mic:
                    self.recognizer.adjust_for_ambient_noise(mic, duration=0.3)
                    print(f"Listening... say {wanted}")
                    audio = self.recognizer.listen(mic, timeout=LISTEN_SECONDS, phrase_time_limit=3)
                # הזיהוי נעשה בשרת של Google, אז צריך אינטרנט
                answer = self.recognizer.recognize_google(audio, language="en-US", show_all=True)
                if answer:
                    heard = [a["transcript"] for a in answer.get("alternative", []) if "transcript" in a]
            except (sr.WaitTimeoutError, sr.UnknownValueError):
                print("Heard nothing")
            except sr.RequestError as error:
                print(f"No internet for speech recognition: {error}")
                time.sleep(2)
            except OSError as error:
                print(f"Microphone problem: {error}")
                time.sleep(2)
            print(f"Heard: {heard}")
            # אם בינתיים התקלה נפתרה או שהמשימה נגמרה, אין למה לענות
            if self.still_needed():
                self.send("VOICE_OK" if words_match(wanted, heard) else "VOICE_FAIL")


def read_lines(port, lines):
    """קורא שורות מהארדואינו ברקע ושם אותן בתור."""
    while True:
        try:
            raw = port.readline()
        except (serial.SerialException, OSError, TypeError):
            lines.put(None)          # החיבור נותק
            return
        line = raw.decode("ascii", errors="ignore").strip()
        if line:
            lines.put(line)


def save_log(mission):
    folder = Path(__file__).parent / "logs"
    folder.mkdir(exist_ok=True)
    path = folder / f"mission_{datetime.now():%Y-%m-%d_%H-%M-%S}.csv"
    with open(path, "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["seconds", "event", "value"])
        rows = [(t, "HP", hp) for t, hp in zip(mission.times, mission.hp)] + mission.events
        for t, event, value in sorted(rows, key=lambda row: row[0]):
            writer.writerow([f"{t:.1f}", event, value])
        writer.writerow([f"{mission.now():.1f}", "RESULT", mission.result])
    print(f"Log saved: {path}")


def draw(ax, mission):
    ax.clear()
    ax.plot(mission.times, mission.hp, color="tab:green", linewidth=2.5, label="HP")
    ax.plot(mission.times, mission.heat, color="tab:red", linewidth=1.5, label="Heat")
    for t, event, name in mission.events:
        if event == "FAULT":
            ax.axvline(t, color="gray", linewidth=0.8, linestyle=":")
            ax.text(t, 103, name, rotation=60, fontsize=8, color="dimgray")
    ax.set_xlim(0, max(mission.length, 10))
    ax.set_ylim(0, 100)
    ax.set_xlabel("Seconds")
    ax.set_ylabel("%")
    ax.legend(loc="lower left")
    faults = "   ACTIVE: " + ", ".join(mission.active) if mission.active else ""
    ax.set_title(mission.result + faults, pad=45, fontweight="bold",
                 color="tab:red" if mission.active or mission.result == "CRASHED" else "black")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", help="for example COM6")
    parser.add_argument("--no-voice", action="store_true")
    args = parser.parse_args()

    import matplotlib.pyplot as plt
    from matplotlib.animation import FuncAnimation

    port = serial.Serial(args.port or find_port(), BAUD, timeout=1)
    print(f"Connected to {port.port}")

    def send(text):
        print(f"-> {text}")
        port.write((text + "\n").encode("ascii"))

    mission = Mission()
    lines = queue.Queue()
    threading.Thread(target=read_lines, args=(port, lines), daemon=True).start()

    voice = None
    if not args.no_voice:
        voice = VoiceListener(send)
        voice.still_needed = lambda: "COMMS" in mission.active
        voice.start()

    fig, ax = plt.subplots(figsize=(10, 6), num="Mission Control")
    fig.subplots_adjust(top=0.8)
    # v = אישור ידני של הפקודה הקולית
    fig.canvas.mpl_connect("key_press_event",
                           lambda e: send("VOICE_OK") if e.key == "v" else None)

    def update(_frame):
        while not lines.empty():
            line = lines.get()
            if line is None:
                mission.finish("CONNECTION LOST")
                break
            if not line.startswith(("HP:", "HEAT:")):
                print(line)
            word = mission.handle(line)
            if word and voice:
                voice.requests.put(word)
            if line == "CRASH" or line.startswith("LANDED"):
                save_log(mission)
        draw(ax, mission)

    animation = FuncAnimation(fig, update, interval=250, cache_frame_data=False)  # noqa: F841
    plt.show()
    port.close()


if __name__ == "__main__":
    main()
