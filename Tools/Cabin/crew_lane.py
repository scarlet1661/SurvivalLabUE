"""Cross passage seen through the cabin hatch, in ship-local centimetres."""
from kit import *


def crossing(side, low, deck):
    # A real gate at PassageEnd keeps the crew lane separate from the player.
    metal = Paint('57625d', grime=.35, rust=.45, seed=97)
    rail = Paint('b49456', rust=.42, seed=100)
    for sign in (-1, 1):
        y = sign * 65
        case((624, y, 49), (8, 8, 98), metal, b=.9)
        case((624, y, 7), (10, 10, 14), metal, b=.5)
        for z in (46, 91):
            rod((624, y, z), (624, y + 9 * sign, z), 2.6, STEEL)
    for z, r in ((19, 1.4), (54, 1.6), (94, 2.2)):
        rod((624, -65, z), (624, 65, z), r, rail, n=14)
    case((622, -43, 84), (1.1, 28, 14), '2b3432', b=.4)
    stencil('06', (621.3, -43, 84), 12, 7, 'c9c8b6', Y)

    # The lane continues past both sides of the camera frustum. Each off-stage
    # return is hidden by the solid jamb rather than fading in front of a door.
    panel((640,-490,0), X*340, Y*980, deck, cell=17)
    panel((640,490,232), X*340, -Y*980, side, cell=20)
    for s in (-1, 1):
        panel((640, 82 if s>0 else -490, 0), Y*408, Z*232, side, cell=20)
        panel((640 if s>0 else 980, s*490, 0), X*(340*s), Z*232, low, cell=17)
        for x in (659,803):
            box((x,s*245,.13), (3,490,.23), '9e8652')
        for y in (188,355):
            case((970,s*y,96), (17,108,192), metal, b=3)
            case((960,s*y,95), (7,85,174), low, b=2)
            handwheel((950,s*y,102), -X, 17, 1.4, STEEL, 5, 3)
            rod((950,s*y,102), (957,s*y,102), 2.3, STEEL)
            case((905,s*(y+72),217), (146,9,19), low, b=.6)
        case((746,s*160,225), (93,22,7), low, b=.8)
        box((746,s*160,221), (79,13,1.4), 'c9d3d2','Glow')
        light('crew_side_%d' % s, 'point', (740,s*139,201), [.76,.86,1.], radius=287, lumens=565)
    for x, z, r, c in ((665,221,4.8,'8e4635'),(687,218,3.1,'686f62'),(798,225,3.8,'55605a')):
        rod((x,-490,z), (x,490,z), r,c, n=16)
        for y in range(-480,481,120):
            case((x,y,(z+232)/2), (r*2.3,4,232-z+r*2.1), metal, b=.55)
    panel((980,490,0), -Y*980, Z*106, low, cell=18)
    panel((980,490,106), -Y*980, Z*126, side, cell=18)

    # Deck armourer. The work surface is 196 x 60 at z=95. Keep its middle
    # empty for the character's hands. The face of each cabinet opens inwards.
    enamel = Paint('344746', rust=.49, grime=.4, seed=106)
    for s in (-1,1):
        case((870,s*108,115), (66,20,230), metal, b=1.2)
        case((957,s*90,99), (38,32,197), enamel, b=1.2)
        for k in range(7):
            z=24+23*k
            case((937,s*90,z), (2,29,22), low, b=.45)
            box((935.5,s*90,z+1), (1.4,9,4), 'b1b29c')
            case((934,s*90,z-4), (4,14,1.3), STEEL, b=.28)
        case((976,s*59,126), (8,6,197), low, b=.7)
    case((870,0,210), (66,196,39), enamel, b=1.1)
    case((836,0,209), (2.2,184,30), '242d2a', b=.55)
    han('枪匠',(834.65,-21,209),36,15,'d2cdb8',Y)
    stencil('03',(834.65,57,209),19,12,'caa461',Y)
    box((834.7,34,209), (.3,1,19), '867556')
    case((860,0,45), (51,194,89), enamel, b=1)
    case((860,0,91.8), (60,196,5.6), '796047', 'Wood', b=.7, wear=0)
    case((860,0,94.8),(59,194,.4),'282e29','Rubber',b=.13,wear=0)
    for y in (-77,-38,0,38,77):
        case((833,y,48),(3,32,68), metal,b=.8)
        for z in (60,64,68,72):
            box((831.3,y,z),(.8,21,1.4),'242927')
    # Bins and fibre cases against the rear wall break up the silhouette.
    for shelf in (107, 142, 179):
        case((966,0,shelf), (24,146,3), low, b=.5)
        for j in range(6):
            y = -60+24*j
            height = 14+((j+2)*shelf)%12
            case((967,y,shelf+1.5+height/2), (19,21,height), ('606253','716248','495854')[(j+shelf)%3], b=.7)
            box((957.2,y,shelf+height*.56), (.7,9,4), 'ada991')
            box((956.7,y,shelf+height*.56), (.35,6,.68), '4b4d43')
    case((867,0,188), (14,114,5), low, b=.6)
    box((867,0,185.3), (8,104,.8),'e5cfab','Glow')
    light('crew_bench','rect',(862,0,180),[1.,.84,.63],(.78,0,-.63),size=[86,8],radius=211,lumens=668)
    light('crew_lane','point',(728,0,194),[.84,.93,1.],radius=310,lumens=435)
