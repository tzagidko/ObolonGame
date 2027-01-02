#include "ObolonInspect.h"
#include "ObolonKeys.h"
#include "ObolonWeapon.h"
#include "ObolonWeaponDisplay.h"

using ObolonKeys::Curve;

namespace
{
    /** От чего отсчитана точка руки. Rest — где она была бы без осмотра, Free — в кадре перед глазами, остальное — на оружии. */
    enum EPlace : uint8 { Rest, Grip, Fore, Mag, Free, Rack, Knob, Drum, Blade, Well };
    using enum FObolonInspect::ECue;

    /** Место и поворот в осях глаз: вперёд, вправо, вверх. Barrel — куда ствол, Top — куда верх. */
    struct FGunKey { float T; FVector At, Barrel, Top; };
    /** Fingers — куда смотрят пальцы, Thumb — куда большой. На оружии всё в его осях. bTips — точки касаются подушечки пальцев, а не ладонь. */
    struct FHandKey { float T; EPlace Place = Rest; FVector At = FVector::ZeroVector, Fingers = FVector::ForwardVector, Thumb = FVector::UpVector; float Fist = -1; bool bTips = false; };
    /** Well — от гнезда, Tilt поворачивает вокруг передней защёлки; Free — в кадре. */
    struct FMagKey { float T; EPlace Place; FVector At, Barrel, Top; float Tilt = 0; };
    struct FNumber { float T, V; };
    struct FCueKey { float T; FObolonInspect::ECue Cue; };
    struct FSpan { float From = 0, To = 0; };
    struct FAct
    {
        float Long = 0;
        TArray<FGunKey> Gun;
        TArray<FHandKey> Left, Right;
        TArray<FMagKey> Magazine;
        TArray<FNumber> Open, Cycle, Spin, Chest;
        TArray<FCueKey> Cues;
        FSpan Twirl, Flip; // крутит на пальце, подбрасывает
    };

    // Глаза — начало координат, вперёд X, вправо Y, вверх Z. Ключи подобраны по суставам: запястье не дальше 76°, предплечье не дальше 127°.
    const FAct& ActOf(EObolonInspect Kind)
    {
        static FAct All[int32(EObolonInspect::Count)];
        if (All[1].Long > 0) return All[int32(Kind)];
        // Левый бок, барабан в сторону — видны донца всех шести, — прокрутил, закрыл, крутанул на пальце.
        {
            FAct& M = All[int32(EObolonInspect::Revolver)];
            M.Long = 5.7f;
            M.Gun = {{0, {31.5, 8, -5}, {.25, -.9, .4}, {0, .35, .9}}, {.75f, {31.5, 8, -4.5}, {.2, -.9, .5}, {0, .45, .9}},
                {1.25f, {29.5, 5, -7}, {.785, -.455, .42}, {-.4, .5, .8}}, {3.05f, {29.5, 5, -7}, {.785, -.455, .4}, {-.4, .48, .8}},
                {3.5f, {30.5, 7, -6}, {.5, -.6, .45}, {-.2, .3, .9}}, {3.85f, {31.5, 7, -7}, {.4, -.3, .85}, {-.8, -.1, .5}},
                {5, {31.5, 7, -7}, {.4, -.3, .85}, {-.8, -.1, .5}}, {5.7f, {31.5, 8, -5}, {.5, -.7, .4}, {-.1, .3, .9}}};
            M.Left = {{.7f}, {1.25f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f}, {1.62f, Drum, {1, -2.4, 1.2}, {.3, .9, -.1}, {.3, 0, .95}, .3f, true},
                {1.8f, Drum, {1, -2.4, -1.2}, {.3, .9, -.1}, {.3, 0, .95}, .35f, true}, {2.1f, Drum, {1, -13, -4}, {.3, .9, 0}, {.3, -.1, .95}, .3f},
                {2.65f, Drum, {1, -13, -1}, {.3, .9, 0}, {.3, -.1, .95}, .3f}, {2.86f, Drum, {-.3, -8, 4}, {.53, .67, .53}, {-.85, .3, .43}, .3f}, {3.02f, Drum, {-.3, -3.6, 2}, {.53, .67, .53}, {-.85, .3, .43}, .35f},
                {3.25f, Drum, {0, -1.9, 0}, {.53, .67, .53}, {-.85, .3, .43}, .35f}, {3.4f, Drum, {-.8, -6, 5}, {.53, .67, .53}, {-.85, .3, .43}, .3f}, {3.53f, Drum, {-2, -13, 4}, {.53, .67, .53}, {-.85, .3, .43}, .3f}, {3.8f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f}, {4.4f}};
            M.Open = {{0, 0}, {1, 0}, {1.25f, 1}, {3.02f, 1}, {3.22f, 0}, {5.7f, 0}};
            M.Spin = {{0, 0}, {1.62f, 0}, {1.85f, 240}, {2.3f, 660}, {2.95f, 900}, {5.7f, 900}};
            M.Twirl = {3.85f, 5.1f};
            M.Cues = {{1, Start}, {1.68f, Click}, {1.8f, Click}, {1.93f, Click}, {2.08f, Click}, {2.27f, Click}, {2.52f, Click}, {2.9f, Click}, {3.12f, End}};
        }
        // Один бок, другой, оттянул кожух: в окне патрон.
        {
            FAct& M = All[int32(EObolonInspect::Pistol)];
            M.Long = 5.2f;
            M.Gun = {{0, {31.5, 8, -5}, {.25, -.9, .4}, {0, .35, .9}}, {1.15f, {31.5, 8, -4.5}, {.2, -.9, .5}, {0, .45, .9}},
                {1.85f, {30.5, 6, -7}, {.32, -.27, .88}, {-.45, -.82, .05}}, {2.55f, {30.5, 7, -8}, {.5, -.5, .7}, {-.45, -.7, .3}},
                {4.1f, {30.5, 7, -8}, {.5, -.5, .7}, {-.45, -.7, .3}}, {4.7f, {31.5, 8, -6}, {.5, -.7, .45}, {-.1, .25, .95}},
                {5.2f, {31.5, 8, -6}, {.5, -.7, .45}, {-.1, .25, .95}}};
            M.Left = {{1.6f}, {2.2f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f}, {2.52f, Rack, {-2, -9, 5}, {.5, .8, -.1}, {-.8, .5, .3}, .3f}, {2.72f, Rack, {-1.5, -3.5, 4.5}, {.5, .8, -.1}, {-.8, .5, .3}, .35f},
                {2.9f, Rack, {-1, -1, -1}, {.5, .8, -.1}, {-.8, .5, .3}, .6f}, {3.95f, Rack, {-1, -1, -1}, {.5, .8, -.1}, {-.8, .5, .3}, .6f},
                {4.13f, Rack, {-2, -3.5, 4.5}, {.5, .8, -.1}, {-.8, .5, .3}, .35f}, {4.6f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f}, {5.1f}};
            M.Cycle = {{0, 0}, {2.95f, 0}, {3.25f, .72f}, {3.9f, .72f}, {3.98f, 0}, {5.2f, 0}};
            M.Cues = {{3, Start}, {3.93f, End}};
        }
        // Затвор назад, сверху видны патроны, потом правый бок.
        {
            FAct& M = All[int32(EObolonInspect::Mauser)];
            M.Long = 5.2f;
            M.Gun = {{0, {31.5, 8, -5}, {.25, -.9, .4}, {0, .35, .9}}, {1.05f, {31.5, 8, -4.5}, {.2, -.9, .5}, {0, .45, .9}},
                {1.75f, {29.5, 7, -9}, {.5, -.65, .45}, {-.65, -.05, .75}}, {3.7f, {29.5, 7, -9}, {.5, -.63, .47}, {-.66, -.08, .75}},
                {4.35f, {30.5, 6, -7}, {.32, -.27, .88}, {-.45, -.82, .05}}, {4.75f, {30.5, 6, -7}, {.32, -.27, .88}, {-.45, -.82, .05}},
                {5.2f, {30.5, 7, -8}, {.5, -.5, .7}, {-.45, -.7, .3}}};
            M.Left = {{.9f}, {1.5f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f}, {1.78f, Rack, {-4, -10, 4}, {.5, .8, .1}, {-.55, .3, .75}, .3f}, {1.97f, Rack, {-3.5, -5, 4}, {.5, .8, .1}, {-.55, .3, .75}, .35f},
                {2.15f, Rack, {-3, -2, -1}, {.5, .8, .1}, {-.55, .3, .75}, .55f}, {3.5f, Rack, {-3, -2, -1}, {.5, .8, .1}, {-.55, .3, .75}, .55f},
                {3.66f, Rack, {-4, -5.5, 4}, {.5, .8, .1}, {-.55, .3, .75}, .35f}, {3.8f, Rack, {-5, -13, 4}, {.5, .8, .1}, {-.55, .3, .75}, .35f}, {4.1f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f}, {4.7f}};
            M.Open = {{0, 0}, {2.2f, 0}, {2.5f, 1}, {3.42f, 1}, {3.52f, 0}, {5.2f, 0}};
            M.Cues = {{2.22f, Start}, {3.45f, End}};
        }
        // Левый бок, через верх за рукоять затвора — патронник, — потом магазин: вынул, взглянул, вставил.
        {
            FAct& M = All[int32(EObolonInspect::Rifle)];
            M.Long = 6.2f;
            M.Gun = {{0, {30.5, 10, -11}, {.25, -.85, .45}, {0, .4, .9}}, {1, {30.5, 12, -10.5}, {.28, -.84, .47}, {0, .4, .9}},
                {1.75f, {29.5, 5.5, -13}, {.6, -.3, .72}, {-.48, -.66, .48}}, {3.05f, {29.5, 5.5, -13}, {.6, -.3, .72}, {-.48, -.66, .48}},
                {3.65f, {30.5, 10, -12}, {.35, -.7, .55}, {-.1, .4, .9}}, {6.2f, {30.5, 10, -12}, {.35, -.7, .55}, {-.1, .4, .9}}};
            // От цевья вниз, по левому боку вверх, над крышкой — и сверху на рукоять: сквозь коробку рука не ходит.
            M.Left = {{0, Fore}, {.8f, Fore}, {1.05f, Fore, {1, -9, -8}, {}, {}, .3f}, {1.45f, Knob, {2, -19, 4}, {.3, .9, .1}, {-.9, .3, .3}, .3f},
                {1.75f, Knob, {.5, -10, 10.5}, {.12, .8, -.58}, {-1, .1, 0}, .35f}, {1.95f, Knob, {.6, -5.8, 6}, {.12, .8, -.58}, {-1, .1, 0}, .6f},
                {2.9f, Knob, {.6, -5.8, 6}, {.12, .8, -.58}, {-1, .1, 0}, .6f}, {3.1f, Knob, {0, -14, 11.5}, {.12, .8, -.58}, {-1, .1, 0}, .35f},
                {3.36f, Mag, {2, -15, 4}, {}, {}, .3f}, {3.62f, Mag, {}, {}, {}, .45f}, {3.75f, Mag, {}, {}, {}, .6f}, {5.55f, Mag, {}, {}, {}, .6f}, {5.7f, Mag, {}, {}, {}, .4f}, {6.1f, Fore}};
            M.Magazine = {{0, Well, {0, 0, 0}, {}, {}, 0}, {3.8f, Well, {0, 0, 0}, {}, {}, 0}, {4, Well, {1, 0, -4.5}, {}, {}, 16},
                {4.45f, Free, {25.5, -6, -6}, {.4, -.75, .4}, {-.55, .1, .8}}, {4.95f, Free, {25.5, -5.5, -6}, {.3, -.8, .4}, {-.6, .05, .78}},
                {5.3f, Well, {1, 0, -4.5}, {}, {}, 14}, {5.5f, Well, {0, 0, 0}, {}, {}, 0}, {6.2f, Well, {0, 0, 0}, {}, {}, 0}};
            M.Cycle = {{0, 0}, {2.12f, 0}, {2.4f, .75f}, {2.85f, .75f}, {2.93f, 0}, {6.2f, 0}};
            M.Cues = {{2.14f, Start}, {2.88f, End}, {3.85f, Out}, {5.4f, In}};
        }
        // Рукоять затвора слева, поэтому сначала она, потом правый бок и магазин за рукоятью.
        {
            FAct& M = All[int32(EObolonInspect::Bullpup)];
            M.Long = 6.2f;
            M.Gun = {{0, {30.5, 4, -9}, {.25, -.85, .45}, {0, .4, .9}}, {.9f, {29.5, 6, -10}, {.25, -.85, .45}, {0, .4, .9}},
                {1.9f, {29.5, 6, -10}, {.3, -.83, .45}, {0, .4, .9}}, {2.55f, {30.5, 4, -11}, {.5, -.1, .85}, {-.45, -.8, .3}},
                {3.2f, {30.5, 4, -11}, {.5, -.05, .85}, {-.43, -.82, .28}}, {3.8f, {28.5, -2.5, -12.5}, {.5, -.6, .6}, {-.2, .4, .85}},
                {6.2f, {28.5, -2.5, -12.5}, {.5, -.6, .6}, {-.2, .4, .85}}};
            M.Left = {{0, Fore}, {.5f, Fore}, {.64f, Fore, {0, -3, -7}, {}, {}, .3f}, {.9f, Knob, {-.5, -13, -3}, {.3, .9, .2}, {-.2, -.1, .95}, .3f}, {1.1f, Knob, {0, -3, 0}, {.3, .9, .2}, {-.2, -.1, .95}, .6f},
                {1.75f, Knob, {0, -3, 0}, {.3, .9, .2}, {-.2, -.1, .95}, .6f}, {1.95f, Knob, {-1, -9, 0}, {.3, .9, .2}, {-.2, -.1, .95}, .35f}, {2.1f, Knob, {-2, -16, -3}, {.3, .9, .2}, {-.2, -.1, .95}, .3f},
                {2.4f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f}, {3.05f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f},
                {3.4f, Mag, {7, -16, -8}, {}, {}, .3f}, {3.55f, Mag, {3, -4, -3}, {}, {}, .35f}, {3.68f, Mag, {}, {}, {}, .45f}, {3.8f, Mag, {}, {}, {}, .6f}, {5.52f, Mag, {}, {}, {}, .6f}, {5.62f, Mag, {2, -3, -2}, {}, {}, .35f},
                {5.77f, Mag, {5, -11, -6}, {}, {}, .3f}, {5.95f, Fore, {-3, -9, -8}, {}, {}, .3f}, {6.18f, Fore}};
            M.Magazine = {{0, Well, {0, 0, 0}, {}, {}, 0}, {3.85f, Well, {0, 0, 0}, {}, {}, 0}, {4.05f, Well, {0, 0, -5}, {}, {}, 0}, {4.2f, Well, {0, -6, -9}, {}, {}, 0},
                {4.45f, Free, {25.5, -11, -6}, {.4, -.75, .4}, {-.55, .1, .8}}, {4.95f, Free, {25.5, -10.5, -6}, {.3, -.8, .4}, {-.6, .05, .78}},
                {5.17f, Well, {0, -6, -9}, {}, {}, 0}, {5.32f, Well, {0, 0, -5}, {}, {}, 0}, {5.5f, Well, {0, 0, 0}, {}, {}, 0}, {6.2f, Well, {0, 0, 0}, {}, {}, 0}};
            M.Cycle = {{0, 0}, {1.15f, 0}, {1.4f, 1}, {1.72f, 1}, {1.8f, 0}, {6.2f, 0}};
            M.Cues = {{1.17f, Start}, {1.74f, End}, {3.9f, Out}, {5.4f, In}};
        }
        // Левая держит за цевьё, правая открывает затвор до конца.
        {
            FAct& M = All[int32(EObolonInspect::Bolt)];
            M.Long = 5.8f;
            M.Gun = {{0, {30.5, 10, -10}, {.36, -.8, .45}, {0, .4, .9}}, {.95f, {30.5, 12, -9.5}, {.28, -.84, .47}, {0, .4, .9}},
                {1.7f, {27, 8, -12}, {.66, -.42, .5}, {-.58, -.25, .68}}, {3.9f, {27, 8, -12}, {.66, -.42, .5}, {-.58, -.25, .68}},
                {4.6f, {26, 6, -13}, {.68, -.35, .55}, {-.5, -.62, .5}}, {5.8f, {26, 6, -13}, {.68, -.33, .56}, {-.48, -.64, .5}}};
            M.Left = {{0, Fore}, {.95f, Fore}, {1.7f, Fore, {-5, 0, 0}}, {5.8f, Fore, {-5, 0, 0}}};
            M.Right = {{0, Grip}, {1.55f, Grip}, {1.85f, Knob, {-2, 3.5, 1}, {.55, -.75, .3}, {.4, .2, .9}, .4f}, {2, Knob, {-1, 2, 0}, {.55, -.75, .3}, {.4, .2, .9}, .6f},
                {3.85f, Knob, {-1, 2, 0}, {.55, -.75, .3}, {.4, .2, .9}, .6f}, {4, Knob, {-2, 3.5, 1}, {.55, -.75, .3}, {.4, .2, .9}, .4f}, {4.35f, Grip}};
            M.Open = {{0, 0}, {2.02f, 0}, {2.2f, .28f}, {2.5f, 1}, {3.35f, 1}, {3.62f, .28f}, {3.82f, 0}, {5.8f, 0}};
            M.Chest = {{0, 0}, {1, 0}, {1.7f, 13}, {5.8f, 13}};
            M.Cues = {{2.05f, Start}, {3.45f, End}};
        }
        // Переломил шире, чем при перезарядке: иначе донца гильз закрывает колодка. Посмотрел, захлопнул рывком вверх.
        {
            FAct& M = All[int32(EObolonInspect::Break)];
            M.Long = 5.2f;
            M.Gun = {{0, {30.5, 10, -8}, {.52, -.7, .46}, {0, .4, .9}}, {.95f, {30.5, 11, -8}, {.28, -.84, .47}, {0, .4, .9}},
                {1.5f, {27.5, 5, -9.5}, {.42, -.52, .74}, {-.62, .3, .66}}, {2.05f, {25.7, 1.5, -10}, {.43, -.26, .86}, {-.73, .46, .51}},
                {3.2f, {25.7, 1.2, -10}, {.44, -.24, .86}, {-.73, .47, .5}}, {3.5f, {26.5, 3, -11}, {.55, -.4, .7}, {-.62, .35, .7}},
                {3.66f, {28, 5, -9.5}, {.5, -.45, .74}, {-.66, .25, .72}}, {4.2f, {27.5, 8, -11}, {.62, -.45, .6}, {-.55, -.5, .62}},
                {5.2f, {27.5, 8, -11}, {.62, -.43, .61}, {-.54, -.52, .61}}};
            M.Left = {{0, Fore}, {3.7f, Fore}, {4.2f, Fore, {-5, 0, 0}}, {5.2f, Fore, {-5, 0, 0}}};
            M.Open = {{0, 0}, {1.5f, 0}, {2, 1.3f}, {3.4f, 1.3f}, {3.6f, 0}, {5.2f, 0}};
            M.Cues = {{1.5f, Start}, {3.52f, End}};
        }
        // Одна сторона клинка, другая, палец вдоль лезвия, подбросил и перехватил.
        {
            FAct& M = All[int32(EObolonInspect::Knife)];
            M.Long = 4.9f;
            M.Gun = {{0, {31.5, 4, -7}, {.1, -.35, .9}, {.1, .95, .3}}, {.75f, {31.5, 4.5, -7}, {.15, -.45, .85}, {.05, .9, .45}},
                {1.45f, {31.5, 5, -7}, {.3, -.1, .9}, {-.45, -.82, .2}}, {1.85f, {31.5, 5, -7}, {.3, -.05, .9}, {-.4, -.85, .2}},
                {2.4f, {30.5, 6, -8}, {.3, -.8, .5}, {0, .5, .8}}, {3.6f, {30.5, 6, -8}, {.28, -.82, .48}, {-.02, .48, .82}},
                {4, {31.5, 6, -9}, {.35, -.6, .65}, {0, .7, .7}}, {4.9f, {31.5, 6, -9}, {.35, -.6, .65}, {0, .7, .7}}};
            M.Left = {{1.3f}, {1.95f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f},
                {2.45f, Blade, {.39, 0, -.197}, {-.44, .62, .48}, {.33, -.3, .81}, .25f, true},
                {2.6f, Blade, {.39, 0, -.08}, {-.44, .62, .48}, {.33, -.3, .81}, .25f, true},
                {3.35f, Blade, {.684, 0, -.068}, {-.44, .62, .48}, {.33, -.3, .81}, .25f, true},
                {3.5f, Blade, {.726, 0, -.239}, {-.44, .62, .48}, {.33, -.3, .81}, .25f, true}, {3.95f, Free, {34.5, -16, -26}, {.75, .35, .3}, {.3, .1, .9}, .35f},
                {4.5f}};
            M.Right = {{0, Grip}, {3.95f, Grip}, {4.1f, Grip, {}, {}, {}, .35f}, {4.45f, Grip, {}, {}, {}, .35f}, {4.58f, Grip}, {4.9f, Grip}};
            M.Flip = {4.05f, 4.55f};
        }
        // Ладони, сжал кулаки, размял, хрустнул.
        {
            FAct& M = All[int32(EObolonInspect::Fists)];
            M.Long = 4.7f;
            M.Gun = {{0, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}}, {1, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}}};
            M.Left = {{0, Free, {29.5, -9, -7}, {.35, .1, .95}, {0, -1, .1}, .12f}, {1.1f, Free, {29.5, -8.5, -6.5}, {.35, .15, .95}, {0, -1, .1}, .1f},
                {1.45f, Free, {29.5, -8, -7}, {.35, .2, .95}, {0, -1, .1}, .95f}, {1.85f, Free, {29.5, -8, -7}, {.35, .2, .95}, {0, -1, .1}, .95f},
                {2.3f, Free, {29.5, -8, -6}, {.4, .25, .9}, {-.1, -.9, .3}, .15f}, {2.95f, Free, {28.5, -4.2, -6}, {.3, .9, .35}, {-.3, -.3, .9}, .7f},
                {3.15f, Free, {28.5, -3.2, -6}, {.3, .9, .35}, {-.3, -.3, .9}, .8f}, {3.5f, Free, {28.5, -3.2, -6.3}, {.25, .85, .45}, {-.35, -.35, .85}, .8f},
                {3.9f, Free, {29.5, -6, -6}, {.35, .5, .8}, {0, -.85, .5}, .3f}, {4.7f, Free, {29.5, -8, -8}, {.4, .2, .9}, {0, -1, .2}, .4f}};
            M.Right = {{0, Free, {29.5, 9, -7}, {.35, -.1, .95}, {0, 1, .1}, .12f}, {1.1f, Free, {29.5, 8.5, -6.5}, {.35, -.15, .95}, {0, 1, .1}, .1f},
                {1.45f, Free, {29.5, 8, -7}, {.35, -.2, .95}, {0, 1, .1}, .95f}, {1.85f, Free, {29.5, 8, -7}, {.35, -.2, .95}, {0, 1, .1}, .95f},
                {2.3f, Free, {29.5, 8, -6}, {.4, -.25, .9}, {-.1, .9, .3}, .15f}, {2.95f, Free, {28.5, 5, -7}, {.45, -.75, .4}, {-.3, .3, .9}, .95f},
                {3.5f, Free, {28.5, 4.6, -7}, {.45, -.75, .45}, {-.3, .35, .88}, 1}, {3.9f, Free, {29.5, 7, -6}, {.4, -.4, .8}, {0, .9, .4}, .4f},
                {4.7f, Free, {29.5, 8, -8}, {.4, -.2, .9}, {0, 1, .2}, .4f}};
        }
        return All[int32(Kind)];
    }

    FQuat Frame(const FVector& X, const FVector& Z) { return FRotationMatrix::MakeFromXZ(X, Z).ToQuat(); }
    FQuat Turned(const FRotator& R, float Share) { return FQuat::Slerp(FQuat::Identity, R.Quaternion(), Share); }
    float Number(const TArray<FNumber>& Keys, float T)
    {
        if (!Keys.Num()) return 0;
        double V[1];
        Curve(Keys.Num(), T, [&](int32 I) { return Keys[I].T; }, [&](int32 I, double (&X)[1]) { X[0] = Keys[I].V; }, V);
        return float(V[0]);
    }
    /** Ключи уже в мире: кривая ведёт место, два направления и ещё одно число. */
    FTransform Along(int32 Num, float T, TFunctionRef<float(int32)> At, TFunctionRef<FTransform(int32, double&)> Key, double* Extra = nullptr)
    {
        double V[10];
        Curve(Num, T, At, [&](int32 I, double (&X)[10])
        {
            X[9] = 0;
            const FTransform K = Key(I, X[9]);
            const FVector P = K.GetLocation(), F = K.GetRotation().GetForwardVector(), U = K.GetRotation().GetUpVector();
            for (int32 C = 0; C < 3; ++C) { X[C] = P[C]; X[3 + C] = F[C]; X[6 + C] = U[C]; }
        }, V);
        if (Extra) *Extra = V[9];
        return FTransform(Frame(FVector(V[3], V[4], V[5]), FVector(V[6], V[7], V[8])), FVector(V[0], V[1], V[2]));
    }
    /** Оборот разгоняется и останавливается плавно, а в середине идёт ровно. */
    double Wheel(double U)
    {
        constexpr double R = .25, K = 2 * R * (1 - R);
        return U < R ? U * U / K : U > 1 - R ? 1 - (1 - U) * (1 - U) / K : (U - R / 2) / (1 - R);
    }
}

bool FObolonShownRound::IsSeen(int32 Ammo, int32 Full, float Open) const
{
    if (When == TEXT("Chamber")) return Ammo > 0 && Open > .03f;
    if (When == TEXT("Stack")) return Ammo > Index && Open > .03f;
    if (When == TEXT("Spent")) return Index < Full - Ammo;
    return Ammo < 2; // последний патрон уже в стволе
}

EObolonInspect FObolonInspect::KindOf(const UObolonWeapon* W)
{
    if (!W) return EObolonInspect::None;
    if (W->WeaponCategory == EObolonWeaponCategory::Fists) return EObolonInspect::Fists;
    const UObolonWeaponAnimSet& Set = W->GetAnim();
    if (W->WeaponCategory == EObolonWeaponCategory::Melee) return Set.Hold == EObolonHold::Knife ? EObolonInspect::Knife : EObolonInspect::None;
    if (!W->IsGun() || W->WeaponMesh.IsNull()) return EObolonInspect::None;
    if (Set.Hold == EObolonHold::Pistol) return Set.Reload == EObolonReloadStyle::Cylinder ? EObolonInspect::Revolver : Set.Reload == EObolonReloadStyle::Clip ? EObolonInspect::Mauser : EObolonInspect::Pistol;
    if (Set.Reload == EObolonReloadStyle::Break) return EObolonInspect::Break;
    if (Set.Reload == EObolonReloadStyle::Rear) return EObolonInspect::Bullpup;
    return W->ActionTurn.IsNearlyZero() ? EObolonInspect::Rifle : EObolonInspect::Bolt;
}

FTransform FObolonInspect::Eyes(const FVector& Feet, float Yaw)
{
    const UObolonInspectSettings& Rules = UObolonInspectSettings::Get();
    return FTransform(FRotator(Rules.Pitch, Yaw, 0), Feet + FRotator(0, Yaw, 0).RotateVector(Rules.Eye));
}

void FObolonInspect::Begin(EObolonInspect In)
{
    Kind = In;
    Time = 0;
    Shown = FShown();
    for (TArray<FVector>& P : Pads) P.Reset();
}

float FObolonInspect::GetLong() const { return ActOf(Kind).Long; }

void FObolonInspect::Step(float Dt, TFunctionRef<void(ECue)> Cue)
{
    if (!IsOn()) return;
    const float Was = Time;
    Time += Dt * UObolonInspectSettings::Get().Pace;
    for (const FCueKey& K : ActOf(Kind).Cues) if (Was < K.T && Time >= K.T) Cue(K.Cue);
}

void FObolonInspect::Pose(FObolonRiderPose& P, ObolonRider::FHeld& Held, const FVector& Feet, float Yaw, const UObolonWeaponDisplayComponent& Gun, const ObolonRider::FCarry& C, const FObolonRiderRig& Rig)
{
    const FAct& M = ActOf(Kind);
    const UObolonWeapon* W = Gun.GetWeapon();
    if (!M.Gun.Num()) return;
    const float T = FMath::Min(Time, M.Long);
    Shown.Open = Number(M.Open, T);
    Shown.Cycle = Number(M.Cycle, T);
    Shown.Spin = Number(M.Spin, T);

    // Корпус стоит ровно, таз остаётся за ногами. Голова наклонена к оружию: со стороны видно, куда он смотрит.
    const float Pelvis = P.Body.Yaw + P.Twist, Turn = Number(M.Chest, T);
    P.Body = FRotator(P.Body.Pitch * .3, Yaw + Turn, P.Body.Roll * .3);
    P.Twist = FMath::FindDeltaAngleDegrees(Yaw + Turn, Pelvis);
    P.Head = FRotator(-9, Yaw, 0);
    P.Curl = 3;
    P.Wrist = P.Plumb = 1;
    P.Elbows = .32f;
    P.Loose = P.Index = P.Pinch = 0;

    const FTransform Eye = Eyes(Feet, Yaw);
    FTransform Hold = Along(M.Gun.Num(), T, [&](int32 I) { return M.Gun[I].T; }, [&](int32 I, double&) { const FGunKey& K = M.Gun[I]; return FTransform(Frame(K.Barrel, K.Top), K.At) * Eye; });
    FTransform Fist = Hold; // кулак: где рукоять была бы в нём
    const FQuat Blades = C.Hold == ObolonRider::EHold::Knife && W ? W->GetAnim().HandTurn.Quaternion() : FQuat::Identity;
    bool bFree = false, bSpins = false;
    // Пальцы раскрываются до броска и смыкаются, когда нож уже лёг.
    float Toss = M.Flip.To > 0 ? FMath::SmoothStep(M.Flip.From - .12f, M.Flip.From, T) * (1 - FMath::SmoothStep(M.Flip.To, M.Flip.To + .1f, T)) : 0;
    if (T > M.Twirl.From && T < M.Twirl.To)
    {
        // Крутит на указательном пальце: скоба ложится на палец, ствол сначала смотрит вбок от кулака, потом идёт по кругу.
        Toss = FMath::SmoothStep(M.Twirl.From, M.Twirl.From + .25f, T) * (1 - FMath::SmoothStep(M.Twirl.To - .25f, M.Twirl.To, T));
        constexpr double Turns = 3;
        Hold = ObolonRider::Spun(Hold, C.Ring, Toss, UE_TWO_PI * Turns * Wheel(FMath::Clamp((T - M.Twirl.From - .1) / (M.Twirl.To - M.Twirl.From - .3), 0., 1.)));
        bFree = bSpins = true;
    }
    if (T > M.Flip.From && T < M.Flip.To)
    {
        // Подбросил: один оборот вокруг середины, кулак приседает и ловит. Сначала нож выходит из ладони, потом крутится.
        const double U = (T - M.Flip.From) / (M.Flip.To - M.Flip.From), Round = FMath::Clamp((U - .12) / .76, 0., 1.);
        const FVector Middle = Blades.RotateVector(FVector(3.5, 0, 0));
        const FQuat Own = Hold.GetRotation() * FQuat(FVector::YAxisVector, -UE_TWO_PI * (Round * Round * (3 - 2 * Round)));
        Fist.AddToTranslation((FVector(0, 0, -3) + Hold.GetRotation().RotateVector(FVector(0, 4, 0))) * FMath::Sin(UE_DOUBLE_PI * U)); // и чуть отходит: иначе нож задевает большой палец
        Hold = FTransform(Own, Hold.TransformPositionNoScale(Middle) + FVector(0, 0, 36 * U * (1 - U)) - Own.RotateVector(Middle));
        bFree = true;
    }

    // Магазин: из гнезда он выходит прямо или поворотом, дальше его держит рука перед глазами.
    const FTransform Home = Gun.GetMagazineHome(Shown.Open);
    FTransform Clip = Home * Hold;
    if (M.Magazine.Num())
        Clip = Along(M.Magazine.Num(), T, [&](int32 I) { return M.Magazine[I].T; }, [&](int32 I, double&)
        {
            const FMagKey& K = M.Magazine[I];
            if (K.Place == Free) return FTransform(Frame(K.Barrel, K.Top), K.At) * Eye;
            const FVector Catch(4.2, 0, .8);
            return FTransform(-Catch) * FTransform(FRotator(K.Tilt, 0, 0)) * FTransform(Catch + K.At) * Home * Hold;
        });
    Shown.Magazine = Clip.GetRelativeTransform(Hold);

    // Руки: ключ превращается в место кисти, какой оружие стоит в этот кадр, поэтому ладонь едет вместе с ним.
    const float Part = FMath::Max(Shown.Open, Shown.Cycle), Low = C.MagazineLow;
    const bool bRear = C.Style == ObolonRider::EReload::Rear;
    const double Edge = Gun.GetBare().IsValid ? Gun.GetBare().Max.X : 20;
    for (int32 S = 0; S < 2; ++S)
    {
        const TArray<FHandKey>& Keys = S ? M.Right : M.Left;
        const FTransform Own(P.HandTurn(S).Quaternion(), P.Hand(S)), Gripped(Fist.GetRotation() * ObolonRider::GripTurn(), Fist.GetLocation());
        float& Now = S ? P.GripRight : P.GripLeft;
        const double Was = Now < 0 ? P.Grip : Now;
        if (!Keys.Num())
        {
            if (!S) continue;
            P.HandRight = Gripped.GetLocation();
            P.HandTurnRight = Gripped.Rotator();
            Now = .84f;
            continue;
        }
        if (!Pads[S].Num()) for (const FHandKey& K : Keys) Pads[S].Add(K.bTips ? Rig.GetPads(S, K.Fist) : FVector::ZeroVector);
        double Fingers = 0;
        const FTransform At = Along(Keys.Num(), T, [&](int32 I) { return Keys[I].T; }, [&](int32 I, double& Bent)
        {
            const FHandKey& K = Keys[I];
            auto Or = [&](double Usual) { return K.Fist < 0 ? Usual : double(K.Fist); };
            FVector Base = FVector::ZeroVector, Off = K.At;
            switch (K.Place)
            {
            case Rest: Bent = Was; return Own;
            case Grip: Bent = Or(.84); return Gripped;
            case Fore:
            {
                // Цевьё обреза падает вместе со стволами.
                Bent = Or(.82);
                const FQuat Falls = Turned(C.Swing, Shown.Open);
                return FTransform(Falls * Frame(FVector(.5, .78, .28), FVector(.84, -.5, -.1)), C.Hinge + Falls.RotateVector(C.Fore + K.At - C.Hinge)) * Hold;
            }
            case Mag:
                Bent = Or(.6);
                return (bRear ? FTransform(Frame(FVector(.3, .94, .1), FVector(.05, -.05, 1)), K.At + FVector(.7, -.6, FMath::Clamp(Low * .55f, -9.f, -6.f)))
                              : FTransform(Frame(FVector(.88, .42, .2), FVector(-.22, 0, .97)), K.At + FVector(1, -.3, FMath::Clamp(Low * .5f, -9.5f, -6.f)))) * Clip;
            case Free: Bent = Or(.35); return FTransform(Frame(K.Fingers, K.Thumb), K.At) * Eye;
            case Rack: Base = C.Rack + (W ? W->ActionTravel * Part : FVector::ZeroVector); break;
            case Knob: Base = Gun.GetKnob(Part); break;
            case Drum: Base = Gun.GetAction(0, Shown.Open).GetLocation(); break;
            default: Off = Blades.RotateVector(K.At * Edge); break;
            }
            Bent = Or(.35);
            const FTransform Touch = FTransform(Frame(K.Fingers, K.Thumb), Base + Off) * Hold;
            return FTransform(Touch.GetRotation(), Touch.GetLocation() - Touch.GetRotation().RotateVector(Pads[S][I]));
        }, &Fingers);
        P.Hand(S) = At.GetLocation();
        P.HandTurn(S) = At.Rotator();
        Now = float(Fingers);
    }
    Held = ObolonRider::FHeld();
    Held.Gun = Hold;
    Held.bFree = bFree;
    Held.bSpins = bSpins;
    Held.Toss = Toss;
    Held.Open = Shown.Open;
}
