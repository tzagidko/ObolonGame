"""Двоичный FBX 7.x: прочитать дерево узлов и записать обратно. Больше ничего: сетку в шаблоне подменяет npc_build.py."""
import struct
import zlib

import numpy as np

HEAD = b'Kaydara FBX Binary  \x00\x1a\x00'
ARRAY = {'f': '<f4', 'd': '<f8', 'l': '<i8', 'i': '<i4', 'b': '<i1'}
PLAIN = {'Y': '<h', 'C': '<b', 'I': '<i', 'F': '<f', 'D': '<d', 'L': '<q'}


class Node:
    def __init__(self, name, props=(), kids=()): self.name, self.props, self.kids = name, list(props), list(kids)   # props: (type, value)
    def get(self, name): return next((k for k in self.kids if k.name == name), None)
    def all(self, name): return [k for k in self.kids if k.name == name]
    @property
    def value(self): return self.props[0][1] if self.props else None
    @value.setter
    def value(self, v): self.props[0] = (self.props[0][0], v)
    def prop70(self, name):
        p = self.get('Properties70')
        return next((k for k in p.kids if k.props[0][1] == name.encode()), None) if p else None


def load(path):
    b = open(path, 'rb').read()
    if not b.startswith(HEAD): raise ValueError('не двоичный FBX: ' + path)
    version, = struct.unpack_from('<I', b, 23); wide = version >= 7500; rec, size = ('<QQQB', 25) if wide else ('<IIIB', 13)

    def prop(at):
        t = chr(b[at]); at += 1
        if t in PLAIN: n = struct.calcsize(PLAIN[t]); return (t, struct.unpack_from(PLAIN[t], b, at)[0]), at + n
        if t in 'SR': n, = struct.unpack_from('<I', b, at); return (t, b[at + 4:at + 4 + n]), at + 4 + n
        n, packed, long = struct.unpack_from('<III', b, at); raw = b[at + 12:at + 12 + long]; at += 12 + long
        return (t, np.frombuffer(zlib.decompress(raw) if packed else raw, ARRAY[t], n).copy()), at

    def node(at):
        end, count, _, n = struct.unpack_from(rec, b, at); at += size
        if not end: return None, at
        k = Node(b[at:at + n].decode()); at += n
        for _ in range(count): p, at = prop(at); k.props.append(p)
        while at < end:
            c, at = node(at)
            if c is None: break
            k.kids.append(c)
        return k, end

    at, top = 27, []
    while True:
        k, at = node(at)
        if k is None: return version, top, b[at:]
        top.append(k)


def save(path, version, top, foot):
    wide = version >= 7500; rec, size = ('<QQQB', 25) if wide else ('<IIIB', 13); out = bytearray(HEAD + struct.pack('<I', version))

    def write(k):
        at = len(out); out.extend(bytes(size)); name = k.name.encode(); out.extend(name); was = len(out)
        for t, v in k.props:
            out.extend(t.encode())
            if t in PLAIN: out.extend(struct.pack(PLAIN[t], v))
            elif t in 'SR': out.extend(struct.pack('<I', len(v)) + v)
            else: raw = np.asarray(v, ARRAY[t]).tobytes(); z = zlib.compress(raw, 1); out.extend(struct.pack('<III', len(raw) // np.dtype(ARRAY[t]).itemsize, 1, len(z)) + z)
        long = len(out) - was
        if k.kids or not k.props or k.name in ('References', 'AnimationStack', 'AnimationLayer'):
            for c in k.kids: write(c)
            out.extend(bytes(size))
        struct.pack_into(rec, out, at, len(out), len(k.props), long, len(name))
    for k in top: write(k)
    out.extend(bytes(size)); out.extend(foot)
    open(path, 'wb').write(out)


def shapes(objects, links, moves, first=873000000):
    """Каналы мимики: moves — имя -> сдвиг каждой вершины сетки. objects и links — узлы Objects и Connections. Нормали не трогает: у нарисованных лиц они и так сглажены."""
    ours = lambda v: isinstance(v, int) and first <= v < first + 1000          # каналы, записанные раньше: у героя свои, а его файл — шаблон для людей
    objects.kids = [k for k in objects.kids if not (k.props and ours(k.value))]; links.kids = [k for k in links.kids if not any(t == 'L' and ours(v) for t, v in k.props)]
    if not moves: return
    mesh = next(k for k in objects.kids if k.name == 'Geometry').value
    sep = b'\x00\x01'; row = lambda a, b: Node('C', [('S', b'OO'), ('L', a), ('L', b)]); base = first
    objects.kids.append(Node('Deformer', [('L', base), ('S', b'Face' + sep + b'Deformer'), ('S', b'BlendShape')], [Node('Version', [('I', 100)])])); links.kids.append(row(base, mesh))
    for i, (name, d) in enumerate(moves.items()):
        shape, channel, n = base + 1 + 2 * i, base + 2 + 2 * i, name.encode(); at = np.flatnonzero(np.abs(d).max(1) > .002)
        if not len(at): at = np.array([0])
        objects.kids.append(Node('Geometry', [('L', shape), ('S', n + sep + b'Geometry'), ('S', b'Shape')], [Node('Version', [('I', 100)]), Node('Indexes', [('i', at)]), Node('Vertices', [('d', d[at].ravel())]), Node('Normals', [('d', np.zeros(len(at) * 3))])]))
        objects.kids.append(Node('Deformer', [('L', channel), ('S', n + sep + b'SubDeformer'), ('S', b'BlendShapeChannel')], [Node('Version', [('I', 100)]), Node('DeformPercent', [('D', 0.)]), Node('FullWeights', [('d', np.array([100.]))])]))
        links.kids += [row(channel, base), row(shape, channel)]
