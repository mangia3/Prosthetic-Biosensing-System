"""Loopback fixture clock. Device timestamps never depend on playback speed."""
import math
import time


def playback_arguments(parser):
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--speed", type=float, default=1)
    parser.add_argument("--paused", action="store_true")
    return parser


class PlaybackClock:
    def __init__(self, speed, paused, start=0):
        if not math.isfinite(speed) or speed <= 0:
            raise ValueError("Playback speed must be positive and finite")
        self.speed = speed
        self.paused = paused
        self.position = start
        self.anchor = time.monotonic()

    def now(self):
        return self.position if self.paused else self.position + (time.monotonic()-self.anchor)*self.speed

    def control(self, action):
        if action in ("pause", "resume"):
            self.position = self.now()
            self.anchor = time.monotonic()
            self.paused = action == "pause"
        elif self.paused:
            self.position += float(action)
        else:
            return 409, {"error": "Pause before stepping"}
        return 200, {"paused": self.paused, "position": self.now()}
