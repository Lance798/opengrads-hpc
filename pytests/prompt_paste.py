#!/usr/bin/env python3
"""Lines that are pasted at the prompt run one after the other. Added in 2026. GPLv2; see COPYING.

A terminal marks what is pasted, if the program asks for that, and Readline then gives all of it back as one line.
Only the first command ran, without a word on the others. Without the marks each line runs as if it had been typed.
"""
import os
from pathlib import Path
import pty
import re
import select
import sys
import time

launcher, work = sys.argv[1:3]
home = Path(work, 'paste')
home.mkdir()
(home/'ask.gs').write_text("say 'your answer?'\npull answer\nsay 'answer: 'answer\n")
(home/'long.gs').write_text("say 'it begins'\nn = 0\nwhile (n < 1000000000)\n  n = n + 1\nendwhile\nsay 'it ends'\n")


class Session:
    def __init__(self):
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            os.environ.update(HOME=str(home), OPENGRADS_COLOR='0', TERM='xterm', GA_PROGRESS='off', OPENGRADS_HISTORY='0')
            os.environ.pop('INPUTRC', None)
            os.chdir(str(home))
            os.execv(launcher, [launcher, '-bl', '-d', 'gxdummy', '-h', 'gxdummy'])
        self.marks = '\x1b[?2004h' in self.until(r'ga-> ')[1]

    def until(self, pattern, seconds=30):
        """What is printed up to this, without and with the control sequences"""
        raw, end = b'', time.time()+seconds
        while time.time() < end:
            if select.select([self.fd], [], [], 0.1)[0]:
                try:
                    raw += os.read(self.fd, 65536)
                except OSError:
                    break
            text = raw.decode('latin-1')
            plain = re.sub(r'\x1b\[[0-9;?]*[A-Za-z]|\x07|\r', '', text)
            if re.search(pattern, plain):
                return plain, text
        raise AssertionError('no %r within %d s:\n%s' % (pattern, seconds, raw.decode('latin-1')))

    def paste(self, text, pattern, enter='\r'):
        """Paste it, press Return, and give what is printed up to the pattern"""
        text = text.replace('\n', '\r')
        os.write(self.fd, (('\x1b[200~'+text+'\x1b[201~' if self.marks else text)+enter).encode())
        return self.until(pattern)[0]

    def type(self, text, pattern):
        os.write(self.fd, text.encode())
        return self.until(pattern)[0]


def check(true, text):
    if not true:
        raise SystemExit('FAIL: pasted lines\n'+text)


session = Session()
said = session.paste('set line 3\n\n  q config\n\tset line 4\n* a remark\nq undo', r'(?s)can be undone.*ga-> $')
if session.marks:            # each is shown again above what it prints
    commands = re.findall(r'^ga-> (\S.*)$', said, re.M)
    check(commands[-4:] == ['set line 3', 'q config', 'set line 4', 'q undo'] and 'Unknown' not in said, said)
check(said.count('Config:') == 1 and said.count('SET LINE values:') == 2, said)
said = session.type('history\r', r'(?s)\[\d\] history.*ga-> $')
listed = [line for _, line in re.findall(r'\[(\d)\] (\S.*)', said) if line[0] != '*']
check(listed == ['set line 3', 'q config', 'set line 4', 'q undo', 'history'], said)
if session.marks:
    # one line is as ever: it waits, and can be changed; so is a paste of nothing but ends of lines
    said = session.paste('q unn', r'q unn$', enter='')
    said = session.type('\x7f\x7f\x7fundo\r', r'(?s)can be undone.*ga-> $')
    session.paste('\n\n', r'ga-> $')
    # a script that asks gets an answer from the keyboard, and not the next line
    session.paste('ask\nq undo\n', r'your answer\?')
    said = session.type('mine\r', r'(?s)can be undone.*ga-> $')
    check('answer: mine' in said, said)
    # Ctrl-C ends all of them
    session.paste('long\nset line 5\nq config\n', r'it begins')
    time.sleep(0.5)
    said = session.type('\x03', r'(?s)more pasted.*ga-> $')
    check('2 more pasted lines were not run' in said and 'Config:' not in said and 'it ends' not in said, said)
    said = session.type('q config\r', r'(?s)Config:.*ga-> $')
said = session.paste('set line 6\nquit\nq config\n', r'Terminated')
check('Config:' not in said, said)
os.waitpid(session.pid, 0)
print('Pasted lines passed: each runs and is in the history, a script asks the keyboard, Ctrl-C ends all%s' %
      ('' if session.marks else ' (this Readline does not ask for marks)'))
