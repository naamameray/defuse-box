"""
pet_monitor.py — המעקב אחרי חיית המחמד

מה הוא עושה:
  1. מתחבר לארדואינו בכבל USB או ב-Bluetooth (HC-05).
  2. מצייר גרף חי של מצב הרוח והחום, ומסמן כל צורך.
  3. מקשיב למיקרופון של המחשב ומזהה מה אמרתן לחיה.
     זה החישוב שהארדואינו לא יכול לעשות לבד.
  4. שומר יומן של כל חיה בתיקייה logs.

הפעלה:
  python pet_monitor.py               (מוצא את החיבור לבד)
  python pet_monitor.py --port COM6
  python pet_monitor.py --ble           (Bluetooth, מחפש את המודול לפי השם HC-05)
  python pet_monitor.py --no-voice    (בלי מיקרופון)

בחלון הגרף, מקש v מאשר את הפקודה הקולית ידנית. גיבוי להצגה!
"""
import argparse
import asyncio
import csv
import difflib
import queue
import threading
import time
from datetime import datetime
from pathlib import Path

import serial
from serial.tools import list_ports

BAUD = 38400             # חייב להיות זהה ל-Serial.begin בקובץ pet.ino
LISTEN_SECONDS = 5       # כמה זמן לחכות שיתחילו לדבר
MATCH_LEVEL = 0.7        # כמה דומה צריך להיות מה שנשמע (0 עד 1)
BLE_NAME = "HC-05"       # השם של מודול ה-Bluetooth
BLE_RETRY_SECONDS = 3    # כמה לחכות לפני שמנסים להתחבר שוב
BLE_ANSWER_SECONDS = 2   # כמה לחכות לתגובה של החיה לפני שמנסים ערוץ אחר


class Pet:
    """כל מה שידוע על החיה הנוכחית, לפי ההודעות מהארדואינו."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.born = time.time()
        self.alive = False
        self.times, self.mood, self.heat = [], [], []
        self.last_heat = 20
        self.events = []              # (זמן, "NEED"/"CARED"/"STAGE", שם)
        self.needs = []               # מה היא צריכה עכשיו
        self.status = "Waiting for the egg to hatch"

    def age(self):
        return time.time() - self.born

    def handle(self, line):
        """מעדכן את המצב לפי שורה אחת. מחזיר מילה אם צריך להקשיב לה."""
        name, _, value = line.partition(":")
        if name == "BORN":
            self.reset()
            self.alive = True
            self.status = "BABY"
        elif name == "EGG":
            self.alive = False
            self.needs = []
            self.status = "Waiting for the egg to hatch"
        elif name == "MOOD" and value.isdigit():
            if not self.alive:        # התחברנו באמצע המשחק (קורה ב-Bluetooth)
                if not self.times:
                    self.reset()
                self.alive = True
                self.status = "ALIVE"
            self.times.append(self.age())
            self.mood.append(int(value))
            self.heat.append(self.last_heat)
        elif name == "HEAT" and value.isdigit():
            self.last_heat = int(value)
            if self.heat:
                self.heat[-1] = self.last_heat
        elif name == "NEED" and self.alive:
            self.needs.append(value)
            self.events.append((self.age(), "NEED", value))
        elif name == "CARED" and self.alive:
            if value in self.needs:
                self.needs.remove(value)
            self.events.append((self.age(), "CARED", value))
        elif name == "STAGE" and self.alive:
            self.status = value
            self.events.append((self.age(), "STAGE", value))
        elif name == "GROWN":
            self.finish(f"GROWN UP with mood {value}%")
        elif name == "GONE":
            self.finish("YOUR PET LEFT")
        elif name == "VOICE?":
            if self.alive and "LOVE" not in self.needs:
                self.needs.append("LOVE")
            return value
        return None

    def finish(self, status):
        self.alive = False
        self.needs = []
        self.status = status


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
            except (sr.WaitTimeoutError, sr.UnknownValueError):   # שקט, או דיבור לא ברור
                print("Did not catch that")
            except sr.RequestError as error:
                print(f"No internet for speech recognition: {error}")
                time.sleep(2)
            except OSError as error:
                print(f"Microphone problem: {error}")
                time.sleep(2)
            print(f"Heard: {heard}")
            # אם בינתיים הצורך טופל או שהמשחק נגמר, אין למה לענות
            if self.still_needed():
                self.send("VOICE_OK" if words_match(wanted, heard) else "VOICE_FAIL")


class UsbLink:
    """חיבור לארדואינו בכבל USB (או בכל יציאת COM)."""

    def __init__(self, name, lines):
        self.port = serial.Serial(name, BAUD, timeout=1)
        self.lines = lines
        print(f"Connected to {self.port.port}")
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        while True:
            try:
                raw = self.port.readline()
            except (serial.SerialException, OSError, TypeError):
                self.lines.put(None)          # החיבור נותק
                return
            line = raw.decode("ascii", errors="ignore").strip()
            if line:
                self.lines.put(line)

    def send(self, text):
        self.port.write((text + "\n").encode("ascii"))

    def close(self):
        self.port.close()


class LineJoiner:
    """ב-Bluetooth שורה אחת יכולה להגיע בכמה חתיכות. כאן מחברים אותן."""

    def __init__(self):
        self.buffer = b""

    def add(self, data):
        self.buffer += bytes(data)
        *full, self.buffer = self.buffer.split(b"\n")
        lines = [part.decode("ascii", errors="ignore").strip() for part in full]
        return [line for line in lines if line]


class BleLink:
    """חיבור לארדואינו דרך מודול Bluetooth מסוג BLE, שאין לו יציאת COM.

    לכל מודול יש "ערוצים" אחרים, אז לא כותבים אותם מראש: מקשיבים לכל ערוץ
    ששולח נתונים, ועונים בשירות שממנו באמת הגיעו השורות.
    אם החיבור נופל, מנסים להתחבר שוב לבד.
    """

    def __init__(self, address, write_uuid, lines):
        import bleak                          # רק אם באמת משתמשים ב-Bluetooth
        self.bleak = bleak
        self.address = address
        self.write_uuid = write_uuid
        self.lines = lines
        self.client = None
        self.write_char = None
        self.writable = []                    # כל הערוצים שאפשר לכתוב אליהם
        self.answered = None                  # נדלק כשהחיה מגיבה למה ששלחנו
        self.closing = False
        self.loop = asyncio.new_event_loop()
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def _run(self):
        asyncio.set_event_loop(self.loop)
        self.loop.run_until_complete(self._keep_connected())

    async def _keep_connected(self):
        self.stop = asyncio.Event()
        self.answered = asyncio.Event()
        while not self.closing:
            try:
                await self._session()
            except Exception as error:        # כל תקלה: מדווחים ומנסים שוב
                print(f"Bluetooth problem: {error or type(error).__name__}")
            if not self.closing:
                await asyncio.sleep(BLE_RETRY_SECONDS)

    async def _find(self):
        print(f"Looking for {self.address or BLE_NAME}...")

        def is_ours(device, advertisement):
            if self.address:
                return device.address.upper() == self.address.upper()
            name = advertisement.local_name or device.name or ""
            return name.upper().startswith(BLE_NAME)

        return await self.bleak.BleakScanner.find_device_by_filter(is_ours, timeout=10)

    async def _session(self):
        device = await self._find()
        if device is None:
            print("Not found. Is the module powered, and is no phone or other program connected to it?")
            return

        lost = asyncio.Event()

        def on_disconnect(_client):
            self.loop.call_soon_threadsafe(lost.set)

        async with self.bleak.BleakClient(device, disconnected_callback=on_disconnect) as client:
            listening = await self._listen(client)
            if not listening:
                print("This module has no channel that sends data")
                return
            self.client = client
            print(f"Connected to {device.name} over Bluetooth ({device.address})")
            waits = [asyncio.create_task(lost.wait()), asyncio.create_task(self.stop.wait())]
            await asyncio.wait(waits, return_when=asyncio.FIRST_COMPLETED)
            for task in waits:
                task.cancel()
            self.client = None
        if not self.closing:
            print("Bluetooth connection lost")
            self.lines.put(None)

    async def _listen(self, client):
        """נרשם לכל הערוצים ששולחים נתונים, ובוחר לאן לכתוב. מחזיר כמה ערוצים מקשיבים."""
        self.write_char = None
        listening = 0
        for service in client.services:
            if service.uuid[:8] in ("00001800", "00001801", "0000180a", "0000180f"):
                continue                      # שירותים כלליים: שם, סוללה וכו'
            writable = [c for c in service.characteristics
                        if "write" in c.properties or "write-without-response" in c.properties]
            for char in service.characteristics:
                print(f"  {char.uuid}  {', '.join(char.properties)}")
                if self.write_uuid and char.uuid.lower() == self.write_uuid.lower():
                    self.write_char = char
                if "notify" not in char.properties and "indicate" not in char.properties:
                    continue
                try:
                    await client.start_notify(char, self._receiver(char, writable))
                    listening += 1
                except Exception as error:
                    print(f"  could not listen to {char.uuid}: {error}")
                    continue
                if self.write_char is None and writable:
                    self.write_char = self._best_writer(char, writable)
                    self.writable = writable
        return listening

    @staticmethod
    def _best_writer(char, writable):
        # ברוב המודולים אותו ערוץ גם שולח וגם מקבל
        for candidate in writable:
            if candidate.uuid == char.uuid:
                return candidate
        return writable[0]

    def _receiver(self, char, writable):
        joiner = LineJoiner()

        def on_data(_sender, data):
            for line in joiner.add(data):
                self.lines.put(line)
                if line.startswith(("CARED:", "VOICE?:")):
                    self.loop.call_soon_threadsafe(self.answered.set)
                # מכאן באמת מדבר הארדואינו, אז לכאן גם עונים
                if writable and not self.write_uuid and self.writable is not writable:
                    self.write_char = self._best_writer(char, writable)
                    self.writable = writable

        return on_data

    def send(self, text):
        asyncio.run_coroutine_threadsafe(self._write(text), self.loop)

    async def _write(self, text):
        if self.client is None or self.write_char is None:
            print(f"Not connected, could not send {text}")
            return
        # קודם הערוץ הרגיל. אם החיה לא הגיבה, מנסים את האחרים, וזוכרים מי עבד
        options = [self.write_char]
        if not self.write_uuid:
            options += [c for c in self.writable if c is not self.write_char]
        for char in options:
            self.answered.clear()
            try:
                await self.client.write_gatt_char(char, (text + "\n").encode("ascii"),
                                                  response="write" in char.properties)
                await asyncio.wait_for(self.answered.wait(), BLE_ANSWER_SECONDS)
            except asyncio.TimeoutError:
                print(f"No reaction through {char.uuid[:8]}")
                continue
            except Exception as error:
                print(f"Bluetooth could not send {text}: {error or type(error).__name__}")
                if self.client is None:
                    return
                continue
            if char is not self.write_char:
                print(f"{char.uuid[:8]} works, using it from now on")
                self.write_char = char
            return

    def close(self):
        self.closing = True
        self.loop.call_soon_threadsafe(self.stop.set)
        self.thread.join(timeout=5)           # משחרר את המודול לפני שהתוכנה נסגרת


def save_log(pet):
    folder = Path(__file__).parent / "logs"
    folder.mkdir(exist_ok=True)
    path = folder / f"pet_{datetime.now():%Y-%m-%d_%H-%M-%S}.csv"
    with open(path, "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["seconds", "event", "value"])
        rows = [(t, "MOOD", mood) for t, mood in zip(pet.times, pet.mood)] + pet.events
        for t, event, value in sorted(rows, key=lambda row: row[0]):
            writer.writerow([f"{t:.1f}", event, value])
        writer.writerow([f"{pet.age():.1f}", "RESULT", pet.status])
    print(f"Log saved: {path}")


def draw(ax, pet):
    ax.clear()
    ax.plot(pet.times, pet.mood, color="tab:green", linewidth=2.5, label="Mood")
    ax.plot(pet.times, pet.heat, color="tab:red", linewidth=1.5, label="Heat")
    for t, event, name in pet.events:
        if event == "NEED":
            ax.axvline(t, color="gray", linewidth=0.8, linestyle=":")
            ax.text(t, 103, name, rotation=60, fontsize=8, color="dimgray")
    ax.set_xlim(0, max(60, pet.times[-1] + 5 if pet.times else 0))
    ax.set_ylim(0, 100)
    ax.set_xlabel("Age (seconds)")
    ax.set_ylabel("%")
    ax.legend(loc="lower left")
    needs = "   NEEDS: " + ", ".join(pet.needs) if pet.needs else ""
    ax.set_title(pet.status + needs, pad=45, fontweight="bold",
                 color="tab:red" if pet.needs or pet.status == "YOUR PET LEFT" else "black")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", help="for example COM6")
    parser.add_argument("--ble", nargs="?", const="", metavar="ADDRESS",
                        help=f"connect over Bluetooth LE, by the name {BLE_NAME} or by address")
    parser.add_argument("--write-uuid", help="with --ble: force the channel we write to")
    parser.add_argument("--no-voice", action="store_true")
    args = parser.parse_args()

    import matplotlib.pyplot as plt
    from matplotlib.animation import FuncAnimation

    pet = Pet()
    lines = queue.Queue()
    if args.ble is not None:
        link = BleLink(args.ble, args.write_uuid, lines)
    else:
        link = UsbLink(args.port or find_port(), lines)

    def send(text):
        print(f"-> {text}")
        link.send(text)

    voice = None
    if not args.no_voice:
        voice = VoiceListener(send)
        voice.still_needed = lambda: "LOVE" in pet.needs
        voice.start()

    fig, ax = plt.subplots(figsize=(10, 6), num="Pet Monitor")
    fig.subplots_adjust(top=0.8)
    # v = אישור ידני של הפקודה הקולית
    fig.canvas.mpl_connect("key_press_event",
                           lambda e: send("VOICE_OK") if e.key == "v" else None)

    def update(_frame):
        while not lines.empty():
            line = lines.get()
            if line is None:
                pet.finish("CONNECTION LOST")
                continue
            if not line.startswith(("MOOD:", "HEAT:")):
                print(line)
            word = pet.handle(line)
            if word and voice:
                voice.requests.put(word)
            if line == "GONE" or line.startswith("GROWN"):
                save_log(pet)
        draw(ax, pet)

    animation = FuncAnimation(fig, update, interval=250, cache_frame_data=False)  # noqa: F841
    plt.show()
    link.close()


if __name__ == "__main__":
    main()
