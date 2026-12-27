"""Test walks of stage 7: Saved/Stage2/Routes/H*.txt, played by Tools/Interiors/Check.ps1 -Only H.
    .venv/Scripts/python.exe Tools/Interiors/route7.py [names]
H1 the staircase of Pryrichna 19 on foot: the ninth floor, down to the street, up to the sixth, home, H2 every door, window and thing of the flat,
H3 the yard and the arch, H4 the loggia: the frame does not let a person fall out."""
import sys
from route import S_, OUT
from nav import *
from pryrichna import A, W, G, FLOOR, H, HOME, NS, LAND
UP, DOWN, TURN = 10.84, 9.56, 5.75          # the flights of the staircase, the half-landing
Z = lambda k: FLOOR + k * H; HZ = Z(HOME)


def at(R, a, b, z=None): R.go(*W(a, b), G(a, b) if z is None else z)
def begin(R, a, b, yaw, z=None): R.start(*W(a, b), G(a, b) if z is None else z, 90.19 + yaw)


def climb(R, k, up):
    """From the landing of storey k one storey up or down."""
    if up: at(R, UP, 2.1, Z(k)); at(R, UP, TURN, Z(k) + H / 2); at(R, DOWN, TURN, Z(k) + H / 2); at(R, DOWN, 2.0, Z(k + 1))
    else: at(R, DOWN, 2.0, Z(k)); at(R, DOWN, TURN, Z(k) - H / 2); at(R, UP, TURN, Z(k) - H / 2); at(R, UP, 2.0, Z(k - 1))


def stairs():
    R = Script(); R.step('с дев’ятого поверху на вулицю'); begin(R, 9.6, 1.7, 90, Z(NS - 1))
    for k in range(NS - 1, 0, -1): climb(R, k, False); R.add('found', 'D.PRY.House') if 0 else None
    R.step('объявления и ящики у парадного'); at(R, 10.0, 1.9, Z(0)); at(R, 10.75, 2.5, Z(0)); R.add('use', 'PRY.Stairs.Note.Meet'); R.add('close', 'any'); R.add('is', 'PRY.Stairs.Note.Meet', 'Read'); at(R, 10.0, 1.7, Z(0)); R.add('use', 'PRY.Stairs.Note.Door'); R.add('close', 'any'); R.step('на улицу')
    at(R, 8.6, 2.0, Z(0)); at(R, 8.6, 1.75, Z(0)); R.add('use', 'PRY.Stairs.Door.Entry'); at(R, 8.6, -.35, FLOOR); at(R, 8.6, -3.2); R.step('бігом нагору додому'); R.add('run'); at(R, 8.6, -.35, FLOOR); at(R, 8.6, 1.8, Z(0))
    for k in range(HOME): climb(R, k, True)
    R.add('walk'); at(R, 9.0, 1.64, HZ); at(R, 8.4, 1.64, HZ); R.add('is', 'PRY.Home.Door.Entry', 'Closed'); R.add('use', 'PRY.Home.Door.Entry'); at(R, 6.3, 1.7, HZ); R.add('room', 'PRY.Home', 'Occupied'); R.step('останні поверхи'); at(R, 8.5, 1.64, HZ); at(R, 9.4, 1.8, HZ)
    for k in range(HOME, NS - 1): climb(R, k, True)
    R.add('shot', 'H1_top', '180', '0'); return R


def flat():
    R = Script(); I = 'PRY.Home.'; use = lambda n: R.add('use', I + n); g = lambda a, b: at(R, a, b, HZ)
    R.step('кімната'); begin(R, 6.35, 2.0, 180, HZ); g(6.35, 1.2); use('Door.Living'); g(4.7, 1.2); g(4.2, 1.1); use('Books') if 0 else None; g(2.3, 1.15)
    R.step('балкон'); g(1.55, 2.0); use('Door.Loggia'); g(-1.1, 2.05); R.add('use', I + 'Window.3'); R.add('is', I + 'Window.3', 'Open'); R.add('wait', .5); use('Rail'); R.add('wait', 1.5); R.add('is', I + 'Rail', 'Leaning') if 0 else None; g(1.0, 2.0)
    R.step('спальня'); g(1.62, 2.3); use('Door.Bedroom'); g(1.62, 4.5); use('Door.Bedroom'); g(1.3, 4.37); g(-1.5, 4.3); use('Bed'); R.add('panel', 1); R.add('close'); use('NightLamp'); g(1.3, 4.37); g(1.7, 4.6); use('Stash'); R.add('panel', 1); R.add('close'); g(1.62, 4.6); use('Door.Bedroom'); g(1.62, 2.3); g(2.3, 1.2); g(5.0, 1.2); g(6.35, 1.2); g(6.35, 4.0); R.step('кухня'); use('Door.Kitchen'); g(4.75, 4.25); use('Box.Fridge'); R.add('wait', .6); g(4.3, 4.9)
    use('Item.Water'); R.step('ванна і вихід'); g(4.75, 4.2); g(6.35, 4.1); use('Door.Bath'); g(6.35, 5.4); g(6.35, 4.1); g(6.35, 2.0); use('Door.Entry'); g(8.4, 1.64)
    return R


def yard():
    R = Script(); R.step('двір'); begin(R, 8.6, -3.0, 270); at(R, 8.0, -3.2); at(R, .6, -2.9); at(R, -1.9, -2.6); R.step('арка'); at(R, -1.75, 0.5); at(R, -1.4, 4.); at(R, -1.0, 9.0); at(R, -1.4, 4.); at(R, -1.9, -1.8); R.step('навколо клумби'); at(R, -2.2, -6.8); at(R, 1.4, -8.6); at(R, 5.6, -7.4); at(R, 8.2, -4.6); at(R, 8.4, -2.9); at(R, 16.4, -3.0) if 0 else None
    return R


def film():
    """Pictures of the third-person camera in the narrow places (Check.ps1 -Only HV -Render): stairs, landings, rooms, the loggia."""
    R = Script(); shot = lambda n, yaw, pitch=0: R.add('shot', 'HV_' + n, '%.0f' % (90.19 + yaw), pitch)
    begin(R, 8.6, -2.6, 90); shot('entry', 90, 4); R.go(*W(8.6, 1.6), Z(0)) if 0 else None; begin(R, 9.3, 1.6, 90, Z(0)); shot('hall', 60, 0); begin(R, UP, 4.2, 90, Z(0) + .93); shot('flight', 90, 8); begin(R, 10.2, 5.8, 270, Z(4) + H / 2); shot('turn', 270, 12)
    begin(R, 9.2, 1.7, 180, HZ); shot('six', 180, 0); begin(R, 8.6, 1.4, 270, HZ); shot('window', 270, -6)
    begin(R, 6.35, 3.2, 270, HZ); shot('corridor', 270, 0); begin(R, 4.6, 1.3, 180, HZ); shot('living', 150, -4); begin(R, 2.2, 1.2, 0, HZ); shot('rack', 25, -4); begin(R, -1.4, 2.1, 270, HZ); shot('loggia', 270, -8); shot('loggia2', 200, -4); R.add('use', 'PRY.Home.Rail'); R.add('wait', 1.2); shot('lean', 270, -10); shot('lean2', 225, -6); shot('lean3', 330, -6); begin(R, 1.5, 4.7, 180, HZ); shot('bedroom', 195, -6); begin(R, 4.3, 5., 90, HZ); shot('kitchen', 120, -6); return R


def main():
    only = sys.argv[1:]
    for name, f in dict(H1=stairs, H2=flat, H3=yard, HV=film).items():
        if only and name not in only: continue
        print(name, f().write(OUT / (name + '.txt')), 'lines')


if __name__ == '__main__': main()
