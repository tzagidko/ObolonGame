"""Голоса охраны: список фраз для записи, обработка записей и два сигнала игроку.

    python Tools/NPC/voices.py            всё сразу
Фразы берёт из Source/Obolon/ObolonVoice.cpp и пишет список для записи в Docs/AI/VoiceLines.md.
Записи кладут в SourceArt/NPC/Voices/Raw/<голос>/<реплика>.wav, например Raw/Stilko/Who_1.wav. Голос — имя модели (Stilko, Yemets, Zhukov, Karabanov, Pinchuk, Boss)
или A и B: их берут те, чьего голоса нет. Готовое — SourceArt/NPC/Voices/S_Voice_<голос>_<реплика>.wav: тишина по краям срезана, гул ниже 80 Гц убран, громкость одна.
В игру: Tools/NPC/Import.ps1 -Step Voices.
"""
import re, sys, wave
from pathlib import Path
import numpy as np
from scipy.signal import butter, resample_poly, sosfilt
ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / 'SourceArt' / 'NPC' / 'Voices'
RATE = 48000
WHEN = dict(Notice='Насторожился', Demand='Требует уйти', Spotted='Обнаружил', CallAll='Зовёт своих', Lost='Потерял', Calm='Успокоился', Hurt='Ранен', Death='Погиб', Grenade='Граната', Reload='Перезаряжается', Flank='Обходит', Order='Главарь отзывает')
HOW = dict(Notice='вполголоса, настороженно', Demand='твёрдо, громко; «Last» — жёстче', Spotted='крик', CallAll='крик во весь голос', Lost='громко, зло', Calm='ворчание себе под нос', Hurt='вскрик, потом слова', Death='короткий стон или выдох, без слов, три разных', Grenade='крик', Reload='громко, быстро', Flank='громко, быстро', Order='властно')


def sets():
    """[(случай, имя набора, [строки])] — та же таблица, что в игре."""
    text = (ROOT / 'Source' / 'Obolon' / 'ObolonVoice.cpp').read_text(encoding='utf8')
    return [(m[1], m[2], re.findall(r'TEXT\("([^"]*)"\)', m[3])) for m in re.finditer(r'\{EObolonCall::(\w+), TEXT\("(\w+)"\), \{(.*?)\}\},', text)]


def script(table):
    out = ['# Фразы охраны для записи', '', 'Файл пишет `Tools/NPC/voices.py` из таблицы в `ObolonVoice.cpp`: править фразы — там.', '', 'Каждую фразу записать два-три раза и оставить лучшую. Формат — WAV, 44,1 или 48 кГц, моно. Микрофон в 20–30 см, комната без эха, без фоновой музыки. Имя файла — из первого столбца.', '']
    n = 0
    for call in dict.fromkeys(c for c, *_ in table):
        out += [f'## {WHEN[call]}', '', f'Как сказать: {HOW[call]}.', '', '| Файл | Фраза |', '| --- | --- |']
        for c, name, lines in table:
            if c == call: out += [f'| `{name}_{i + 1}.wav` | {t or "стон, без слов"} |' for i, t in enumerate(lines)]; n += len(lines)
        out.append('')
    out.insert(4, f'На один голос — {n} коротких реплик, это минут десять записи. Двух голосов хватает на всех; своего голоса у человека нет — он говорит голосом A или B.'); out.insert(5, '')
    (ROOT / 'Docs' / 'AI' / 'VoiceLines.md').write_text('\n'.join(out), encoding='utf8'); return n


def read(p):
    with wave.open(str(p)) as w:
        raw, width, ch, rate = w.readframes(w.getnframes()), w.getsampwidth(), w.getnchannels(), w.getframerate()
    if width == 3: a = np.frombuffer(raw, 'u1').reshape(-1, 3).astype(np.int32); x = ((a[:, 0] | a[:, 1] << 8 | a[:, 2] << 16) ^ 0x800000) - 0x800000; x = x / 2 ** 23
    elif width == 2: x = np.frombuffer(raw, '<i2') / 32768
    else: sys.exit(f'{p}: нужен WAV 16 или 24 бита')
    x = x.reshape(-1, ch).mean(1); return resample_poly(x, RATE // np.gcd(RATE, rate), rate // np.gcd(RATE, rate)) if rate != RATE else x


def write(p, x):
    with wave.open(str(p), 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())


def clean(x, loud):
    x = sosfilt(butter(2, 80, 'high', fs=RATE, output='sos'), x); k = RATE // 100; e = np.sqrt(np.convolve(x * x, np.ones(k) / k, 'same')); on = np.nonzero(e > max(e.max() * .035, 1e-5))[0]
    x = x[max(0, on[0] - RATE // 50):on[-1] + RATE // 12]; e = np.sqrt((x * x).mean()); x = x / (e + 1e-9) * (.17 if loud else .1); over = np.abs(x).max()
    x = np.tanh(x * 1.1) / np.tanh(1.1) * .95 if over > .95 else x; f = RATE // 200; x[:f] *= np.linspace(0, 1, f); x[-4 * f:] *= np.linspace(1, 0, 4 * f); return x


def signals():
    """Тихий мягкий тон — насторожились; два резких удара вверх — обнаружен."""
    t = np.arange(int(RATE * .7)) / RATE; x = sum(g * np.sin(2 * np.pi * f * t) * np.exp(-t / d) for f, g, d in ((392, 1., .16), (588, .45, .12), (784, .16, .07))) * np.minimum(1, t / .018); write(ART / 'S_Signal_Notice.wav', x / np.abs(x).max() * .32)
    t = np.arange(int(RATE * .9)) / RATE; x = np.zeros(len(t)); r = np.random.default_rng(7)
    for at, f in ((0., 740), (.11, 1108)):
        u = t - at; on = u >= 0; u = np.where(on, u, 0)
        for m, g in ((1, 1.), (1.5, .5), (2.01, .35), (3.02, .18)): x += on * g * np.sin(2 * np.pi * f * m * u) * np.exp(-u / (.2 / m)) * np.minimum(1, u / .002)
        x += on * r.normal(size=len(t)) * .25 * np.exp(-u / .008)
    x += np.sin(2 * np.pi * 92 * t) * np.exp(-t / .12) * .8; write(ART / 'S_Signal_Spotted.wav', np.tanh(x / np.abs(x).max() * 1.5) * .62)


def main():
    table = sets(); n = script(table); known = {f'{name}_{i + 1}': call for call, name, lines in table for i in range(len(lines))}; signals(); done = {}; odd = []
    for p in sorted((ART / 'Raw').glob('*/*.wav')):
        if p.stem not in known: odd.append(str(p.relative_to(ART))); continue
        write(ART / f'S_Voice_{p.parent.name}_{p.stem}.wav', clean(read(p), known[p.stem] in ('Spotted', 'CallAll', 'Hurt', 'Grenade', 'Reload', 'Flank', 'Order', 'Demand'))); done.setdefault(p.parent.name, set()).add(p.stem)
    print(f'фраз {n}; голосов {len(done)}:', ', '.join(f'{v} {len(s)}/{n}' for v, s in done.items()) or 'записей пока нет'); [print('  ! нет такой реплики:', q) for q in odd]


if __name__ == '__main__': main()
