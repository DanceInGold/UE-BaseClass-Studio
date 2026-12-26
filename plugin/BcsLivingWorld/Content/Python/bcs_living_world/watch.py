"""Reads the log of the editor and finds materials of the living world that do not compile.

Unreal compiles shaders in the background, some of them only when Play is pressed, and tells nobody but the log. A
material that fails once is built again the other way (see materials.py). If that fails too, a window shows the reason.
"""
import os
import re

FAILED = re.compile(r'Failed to compile Material')
# From materials.py: only what comes after this is about the finished material
FINISHED = re.compile(r'BCS Living World: compiles (M_LW_[A-Za-z]+)')
NAME = re.compile(r'M_LW_[A-Za-z]+')
# What Unreal writes in the lines below: the reasons, each on a line of its own
OTHER_LINE = re.compile(r'^\[[\d.:\-]+\]\[\s*\d+\]')
STEP = 4.0


def failures(text):
    """{name of the material: reasons} from a piece of the log."""
    found = {}
    lines = text.splitlines()
    for index, line in enumerate(lines):
        finished = FINISHED.search(line)
        if finished:
            found.pop(finished.group(1), None)
            continue
        if not FAILED.search(line):
            continue
        names = NAME.findall(line)
        if not names:
            continue
        reasons = []
        for below in lines[index + 1:index + 12]:
            if FAILED.search(below):
                break
            if OTHER_LINE.match(below) and 'LogMaterial' not in below:
                break
            words = re.sub(r'^.*?LogMaterial:\s*(?:\w+:\s*)?', '', below).strip()
            if words:
                reasons.append(words)
        known = found.setdefault(names[-1], [])
        known += [reason for reason in reasons if reason not in known]
    return found


class Log(object):
    """The part of a log file that is new since the last look."""

    def __init__(self, folder):
        files = [os.path.join(folder, name) for name in os.listdir(folder) if name.endswith('.log') and '-backup-' not in name]
        self.path = max(files, key=os.path.getmtime) if files else None
        self.place = os.path.getsize(self.path) if self.path else 0

    def news(self):
        if not self.path or os.path.getsize(self.path) <= self.place:
            return ''
        with open(self.path, 'rb') as file:
            file.seek(self.place)
            data = file.read()
        # The last line may still be growing
        end = data.rfind(b'\n') + 1
        self.place += end
        return data[:end].decode('utf-8', 'replace')


class Watch(object):
    """Looks every few seconds. once_more(names) builds materials the other way, tell(text) shows the reasons."""

    def __init__(self, log, once_more, tell):
        self.log, self.once_more, self.tell = log, once_more, tell
        self.wait, self.again, self.told = STEP, set(), set()

    def tick(self, delta):
        self.wait -= delta
        if self.wait > 0.0:
            return
        self.wait = STEP
        found = failures(self.log.news())
        new = sorted(name for name in found if name not in self.again)
        if new:
            self.again.update(new)
            self.once_more(new)
            return
        broken = sorted(name for name in found if name not in self.told)
        if broken:
            self.told.update(broken)
            self.tell('\n\n'.join('{}\n{}'.format(name, '\n'.join(found[name][:6])) for name in broken))
