"""Deterministic original command artwork; no SVG or external renderer."""
from pathlib import Path
import math
import struct
import argparse
import re
import zlib

INK = (39, 55, 70)
BLUE = (25, 106, 190)
PAPER = (239, 244, 248)
GOLD = (232, 177, 77)
GREEN = (22, 134, 83)
RED = (181, 52, 60)
GRAY = (173, 187, 198)

# The command glyphs follow the flat look of a command bar: dark ink, one
# action blue, light page fills and strokes on pixel centers so the 16 px
# frame stays crisp.
COMMAND_INK = (66, 66, 66)
COMMAND_BLUE = (0, 83, 156)
COMMAND_FILL = (246, 246, 246)
COMMAND_PAPER = (255, 255, 255)
COMMAND_FOLDER = (220, 182, 122)
COMMAND_FOLDER_SHADE = (190, 150, 88)
COMMAND_GREEN = (56, 138, 52)
COMMAND_RED = (161, 38, 13)

def rect(x1, y1, x2, y2, color):
    return ("rect", (x1, y1, x2, y2), color)

def polygon(points, color):
    return ("polygon", tuple(points), color)

def line(points, width, color):
    return ("line", (tuple(points), width), color)

def outline(x1, y1, x2, y2, width, color):
    return line(((x1,y1),(x2,y1),(x2,y2),(x1,y2),(x1,y1)), width, color)

def page(x1, y1, x2, y2, fold):
    """A light page with a folded top-right corner and a one-pixel ink edge."""
    edge = ((x1+.5,y1+.5),(x2-fold-.5,y1+.5),(x2-.5,y1+fold+.5),(x2-.5,y2-.5),(x1+.5,y2-.5),(x1+.5,y1+.5))
    return [polygon(((x1,y1),(x2-fold,y1),(x2,y1+fold),(x2,y2),(x1,y2)),COMMAND_FILL),
            line(edge,1,COMMAND_INK),
            line(((x2-fold-.5,y1+.5),(x2-fold-.5,y1+fold+.5),(x2-.5,y1+fold+.5)),1,COMMAND_INK)]

def sheet(x1, y1, x2, y2):
    """A light rectangle with a one-pixel ink edge."""
    return [rect(x1,y1,x2,y2,COMMAND_FILL),outline(x1+.5,y1+.5,x2-.5,y2-.5,1,COMMAND_INK)]

def disk():
    return [rect(2,2,14,14,COMMAND_BLUE),rect(5,3,11,6,COMMAND_PAPER),rect(8,3,10,5,COMMAND_BLUE),
            rect(4,8,12,13,COMMAND_PAPER)]

def stairs(x, y, step, count, color):
    """A two-pixel diagonal built from whole pixels."""
    return [rect(x+i*step,y+i,x+i*step+2,y+i+2,color) for i in range(count)]

def undo_arrow():
    return [line(((5,6),(10,6),(12,7.5),(13,10),(12,12),(10,13),(6,13)),2,COMMAND_BLUE),
            polygon(((1,6),(6,1.5),(6,10.5)),COMMAND_BLUE)]

def mirrored(art):
    def flip(primitive):
        kind, data, color = primitive
        if kind == "rect":
            x1,y1,x2,y2 = data
            return (kind,(16-x2,y1,16-x1,y2),color)
        if kind == "polygon":
            return (kind,tuple((16-x,y) for x,y in data),color)
        points, width = data
        return (kind,(tuple((16-x,y) for x,y in points),width),color)
    return [flip(primitive) for primitive in art]

ART = {
    "new": page(3,1,13,15,3) + [rect(9,8,13,16,COMMAND_FILL),rect(7,10,15,14,COMMAND_FILL),
            rect(10,9,12,15,COMMAND_GREEN),rect(8,11,14,13,COMMAND_GREEN)],
    "open": [rect(1,3,6,5,COMMAND_FOLDER_SHADE),rect(1,4,14,14,COMMAND_FOLDER_SHADE),
             polygon(((3,7),(16,7),(14,14),(1,14)),COMMAND_FOLDER)],
    "save": disk(),
    "save-as": disk() + [polygon(((6,13),(12,7),(15,10),(9,16),(6,16)),COMMAND_FILL),
        polygon(((7,13),(12,8),(14,10),(9,15),(7,15)),COMMAND_FOLDER),
        polygon(((7,13),(9,15),(7,15)),COMMAND_INK)],
    "undo": undo_arrow(),
    "redo": mirrored(undo_arrow()),
    "delete": stairs(3,3,1,10,COMMAND_RED) + stairs(11,3,-1,10,COMMAND_RED),
}

ART.update({
    "menu-add-item": [outline(2,2,12,14,.9,INK),line(((4,5),(10,5)),1,BLUE),line(((4,8),(8,8)),1,GRAY),rect(9,8,11,15,GREEN),rect(6.5,10.5,13.5,12.5,GREEN)],
    "menu-add-separator": [outline(2,2,14,14,.9,INK),line(((4,5),(12,5)),1,GRAY),line(((4,9),(12,9)),2,BLUE),line(((4,12),(12,12)),1,GRAY)],
    "menu-add-submenu": [outline(1,2,10,13,.9,INK),line(((3,5),(8,5)),1,BLUE),polygon(((6,7),(9,9),(6,11)),BLUE),outline(10,8,15,15,.9,INK),line(((11,10),(14,10)),.8,GRAY),line(((11,13),(14,13)),.8,GRAY)],
    "menu-move-up": [line(((3,4),(13,4)),1,GRAY),line(((3,8),(7,8)),1,GRAY),line(((3,12),(7,12)),1,GRAY),rect(10,6,12,14,BLUE),polygon(((8,7),(11,2),(14,7)),BLUE)],
    "menu-move-down": [line(((3,4),(7,4)),1,GRAY),line(((3,8),(7,8)),1,GRAY),line(((3,12),(13,12)),1,GRAY),rect(10,2,12,10,BLUE),polygon(((8,9),(11,14),(14,9)),BLUE)],
})
ART.update({
    "command-check": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,INK),
                      line(((4,8),(7,11),(12,5)),2,GREEN)],
    "command-check-group": [outline(1,1,8,8,1,INK),line(((2,4),(4,6),(7,2)),1.4,GREEN),
                            outline(8,8,15,15,1,INK),line(((10,10),(13,13)),1,GRAY)],
    "command-dropdown": [rect(1,3,15,13,PAPER),outline(1,3,15,13,1,INK),
                         line(((10,3),(10,13)),1,GRAY),polygon(((11,7),(14,7),(12.5,9)),BLUE)],
    "command-popup": [outline(2,1,14,15,1,INK),rect(3,2,13,5,BLUE),
                      line(((4,8),(10,8)),1,GRAY),line(((4,12),(8,12)),1,GRAY),
                      polygon(((10,10),(13,12),(10,14)),BLUE)],
    "command-retry": [line(((12,4),(9,2),(5,3),(2,7),(3,11),(7,14),(11,13),(13,10)),2,BLUE),
                      polygon(((9,6),(14,6),(14,1)),BLUE)],
    "command-browse": [polygon(((1,4),(6,4),(7,6),(15,6),(13,14),(1,14)),GOLD),
                       outline(1,6,13,14,.8,INK),rect(4,10,5.5,11.5,INK),
                       rect(7,10,8.5,11.5,INK),rect(10,10,11.5,11.5,INK)],
    "command-import": [outline(2,8,14,15,1,INK),rect(7,1,9,10,GREEN),
                       polygon(((4,7),(12,7),(8,12)),GREEN)],
    "command-replace": [outline(1,1,9,10,.9,GRAY),outline(7,6,15,15,.9,INK),
                        line(((3,6),(10,6)),1.8,BLUE),polygon(((8,3),(12,6),(8,9)),BLUE)],
    "command-move-left": [rect(6,6,14,10,BLUE),polygon(((1,8),(8,2),(8,14)),BLUE)],
    "command-move-right": [rect(2,6,10,10,BLUE),polygon(((15,8),(8,2),(8,14)),BLUE)],
    "command-add-group": [rect(1,2,15,5,BLUE),line(((3,8),(10,8)),1,INK),
                          line(((3,12),(7,12)),1,GRAY),rect(10,8,12,15,GREEN),rect(7.5,10.5,14.5,12.5,GREEN)],
})

ART["class-list-view"] = [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,6,BLUE),line(((7,3),(7,13)),.8,GRAY),line(((3,8),(5,8)),1,GREEN),line(((9,8),(13,8)),1,INK),line(((3,11),(5,11)),1,GOLD),line(((9,11),(13,11)),1,INK)]
ART["class-property-grid"] = [
    rect(1,1,15,15,PAPER),outline(1,1,15,15,1,INK),
    rect(2,2,14,5,BLUE),line(((3,3.5),(5,3.5)),.8,PAPER),
    line(((7,5),(7,14)),.8,GRAY),line(((2,9),(14,9)),.6,GRAY),
    line(((3,7),(5.5,7)),.8,INK),line(((9,7),(13,7)),.8,GREEN),
    line(((3,12),(5.5,12)),.8,INK),rect(9,10.5,13,13,GOLD),
]

ART.update({
    "class-bitbtn": [rect(1,3,15,13,PAPER),outline(1,3,15,13,1,INK),line(((3,8),(5,10),(8,6)),1.4,GREEN),line(((10,8),(13,8)),1,BLUE)],
    "class-speedbutton": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,INK),polygon(((9,3),(5,9),(8,9),(7,13),(12,6),(9,6)),GOLD)],
    "command-button-cancel": [line(((3,3),(13,13)),2.1,RED),line(((13,3),(3,13)),2.1,RED)],
    "command-button-help": [line(((4,5),(5,3),(10,3),(12,5),(12,7),(8,10),(8,11)),1.8,BLUE),rect(7,13,9,15,BLUE)],
    "command-button-abort": [polygon(((5,1),(11,1),(15,5),(15,11),(11,15),(5,15),(1,11),(1,5)),RED),rect(4,7,12,9,PAPER)],
    "class-togglebox": [rect(1.5,3.5,14.5,12.5,BLUE), outline(1.5,3.5,14.5,12.5,1,INK),
                        line(((4.5,8),(7,10),(11.5,5.5)),1.6,PAPER)],
    "class-checkbox": [rect(1.5,4,9.5,12,PAPER),outline(1.5,4,9.5,12,1,INK),line(((3,8),(5,10),(8,6)),1.5,GREEN),line(((11,6),(15,6)),1,BLUE),line(((11,10),(14,10)),1,GRAY)],
    "class-radio-button": [polygon(tuple((5.5+4*math.cos(i*math.pi/16),8+4*math.sin(i*math.pi/16)) for i in range(32)),INK),polygon(tuple((5.5+3*math.cos(i*math.pi/16),8+3*math.sin(i*math.pi/16)) for i in range(32)),PAPER),polygon(tuple((5.5+1.5*math.cos(i*math.pi/16),8+1.5*math.sin(i*math.pi/16)) for i in range(32)),BLUE),line(((11,6),(15,6)),1,BLUE),line(((11,10),(14,10)),1,GRAY)],
    "class-groupbox": [rect(1,3.5,15,14,PAPER),line(((7,3.5),(15,3.5),(15,14),(1,14),(1,3.5),(2,3.5)),1,INK),line(((3,3.5),(6,3.5)),2,BLUE),outline(3,7,7,11,.8,GRAY),outline(9,7,13,11,.8,GRAY)],
    "class-radio-group": [rect(1,3.5,15,14,PAPER),line(((7,3.5),(15,3.5),(15,14),(1,14),(1,3.5),(2,3.5)),1,INK),line(((3,3.5),(6,3.5)),2,BLUE),polygon(((3,7),(4,6),(5,7),(5,8),(4,9),(3,8)),BLUE),polygon(((3,11),(4,10),(5,11),(5,12),(4,13),(3,12)),GRAY),line(((7,7.5),(12,7.5)),1,INK),line(((7,11.5),(12,11.5)),1,GRAY)],
})

def inside_polygon(points, x, y):
    hit = False
    previous = points[-1]
    for current in points:
        ax, ay = previous; bx, by = current
        if (ay > y) != (by > y) and x < (bx-ax)*(y-ay)/(by-ay)+ax:
            hit = not hit
        previous = current
    return hit

ART.update({
    "pointer": [polygon(((3,1),(3,13),(6,10),(8,15),(10,14),(8,9),(12,9)),INK),polygon(((4,3),(4,10),(6,8),(8,12),(8.5,11.5),(6.5,7.5),(9,7.5)),PAPER)],
    "class-form": [rect(1.5,2,14.5,14,PAPER),outline(1.5,2,14.5,14,1,INK),rect(2,2.5,14,5.5,BLUE),rect(10.5,3,12.5,4.5,PAPER)],
    "class-panel": [rect(2,3,14,13,PAPER),outline(2,3,14,13,1,INK),outline(4,5,12,11,.8,GRAY)],
    "class-button": [rect(2,5,14,11,GRAY),outline(2,5,14,11,1,INK),line(((5,8),(11,8)),1,BLUE)],
    "class-label": [line(((3,12),(8,3),(13,12)),1.5,BLUE),line(((5,9),(11,9)),1.2,BLUE)],
    "class-text-edit": [rect(1.5,4,14.5,12,PAPER),outline(1.5,4,14.5,12,1,INK),
                        line(((4,7),(8,7)),1,BLUE),line(((10,6),(10,10)),1,BLUE),
                        line(((9,6),(11,6)),.7,BLUE),line(((9,10),(11,10)),.7,BLUE)],
    "class-combo": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),rect(10,4,15,12,GRAY),
                    polygon(((11,7),(14,7),(12.5,9)),INK),line(((3,8),(8,8)),1,BLUE)],
    "class-checklistbox": [rect(1,1,15,15,PAPER),outline(1,1,15,15,1,INK),
                           outline(3,3,7,7,.8,INK),line(((3.5,5),(4.8,6.2),(7,3.3)),1,GREEN),
                           outline(3,9,7,13,.8,INK),line(((9,5),(13,5)),1,BLUE),line(((9,11),(13,11)),1,BLUE)],
    "class-checkgroup": [outline(1,3,15,15,1,INK),rect(3,2,9,4,PAPER),line(((4,3),(8,3)),1,BLUE),
                         outline(3,6,6.5,9.5,.8,INK),line(((3.4,7.6),(4.8,9),(6.7,6)),.9,GREEN),
                         outline(3,10.5,6.5,14,.8,INK),line(((8,8),(13,8)),1,BLUE),line(((8,12),(13,12)),1,BLUE)],
    "class-listbox": [rect(2,1.5,14,14.5,PAPER),outline(2,1.5,14,14.5,1,INK),
                      rect(3,6,11,9,BLUE),rect(11.5,2,13.5,14,GRAY),
                      line(((4,4),(9,4)),.8,INK),line(((4,11.5),(9,11.5)),.8,INK)],
    "class-action-list": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,INK),rect(3,3,5,5,GOLD),rect(3,7,5,9,GOLD),rect(3,11,5,13,GOLD),line(((7,4),(12,4)),1,BLUE),line(((7,8),(12,8)),1,BLUE),line(((7,12),(12,12)),1,BLUE)],
    "class-action": [polygon(((8,1),(3,9),(7,9),(6,15),(14,6),(9,6),(11,1)),GOLD),line(((8,1),(3,9),(7,9),(6,15),(14,6),(9,6),(11,1),(8,1)),.7,INK)],
    "class-balloon-hint": [polygon(((1,2),(14,2),(14,10),(8,10),(4,14),(4,10),(1,10)),INK),
                          rect(2,3,13,9,GOLD),line(((4,6),(11,6)),1,INK)],
    "class-taskbar": [rect(2,2,14,10,PAPER),rect(2,2,14,5,BLUE),outline(2.5,2.5,13.5,10,1,INK),
                      rect(11,3,13,4,PAPER),rect(1,9,15,14,INK),rect(2,10,5,13,BLUE),
                      rect(6,10,11,13,GREEN),rect(6,12,10,13,PAPER),rect(12,10,14,13,GOLD)],
    "class-tray-icon": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,10,14,13,BLUE),
                       polygon(((8,9),(11,5),(14,9)),GOLD),line(((4,12),(6,12)),1,PAPER)],
    "class-async-process": [rect(1,3,15,13,PAPER),outline(1,3,15,13,1,INK),rect(2,4,14,6,BLUE),polygon(((5,7),(5,12),(10,9.5)),GREEN)],
    "class-html-viewer": [rect(1,3,15,13,PAPER),outline(1,3,15,13,1,INK),rect(2,4,14,6,BLUE),line(((5,9),(7,11),(11,7)),1,INK)],
    "class-html-database": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,INK),rect(3,3,5,13,BLUE),line(((7,6),(12,6)),1,INK),line(((7,9),(11,9)),1,GRAY)],
    "class-popup-notifier": [rect(1,3,15,13,PAPER),outline(1,3,15,13,1,INK),rect(2,4,10,6,BLUE),
                             line(((11,4),(13,6)),1,INK),line(((13,4),(11,6)),1,INK),
                             line(((3,8),(12,8)),1,GRAY),line(((3,10),(9,10)),1,GRAY)],
    "class-application-properties": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,BLUE),
                                     line(((3,8),(13,8)),1,GRAY),rect(5,6.5,7.5,9.5,INK),
                                     line(((3,11.5),(13,11.5)),1,GRAY),rect(9,10,11.5,13,GOLD)],
    "class-application-events": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,BLUE),
                                 line(((2,10),(5,10),(7,7),(9,12),(11,9),(14,9)),1.2,INK)],
    "class-timer": [polygon(tuple((8+6.3*math.cos(a*math.pi/16),8+6.3*math.sin(a*math.pi/16)) for a in range(32)),INK),
                    polygon(tuple((8+5.1*math.cos(a*math.pi/16),8+5.1*math.sin(a*math.pi/16)) for a in range(32)),PAPER),
                    line(((8,4),(8,8),(11.3,9.8)),1.2,BLUE)],
    "class-component": [rect(4,4,12,12,GOLD),outline(4,4,12,12,1,INK),line(((2,6),(4,6)),1,INK),line(((2,10),(4,10)),1,INK),line(((12,6),(14,6)),1,INK),line(((12,10),(14,10)),1,INK)],
})

ART.update({
    "class-tree-view": [rect(1,1,15,15,PAPER),outline(1,1,15,15,1,INK),
                        line(((4,4),(4,12),(8,12)),.8,GRAY),line(((4,8),(8,8)),.8,GRAY),
                        rect(3,3,6,5,BLUE),rect(8,7,13,9,GOLD),rect(8,11,13,13,GREEN)],
    "class-tree-node": [line(((3,3),(3,10),(8,10)),1,INK),rect(1,1,5,5,BLUE),
                        outline(1,1,5,5,.7,INK),rect(8,7,15,13,GOLD),outline(8,7,15,13,.8,INK)],
    "tree-items": [rect(1,1,11,15,PAPER),outline(1,1,11,15,.8,INK),line(((3,4),(3,11),(6,11)),.8,GRAY),
                   rect(2,3,5,5,BLUE),rect(6,7,10,9,GOLD),rect(6,10,10,12,GREEN),
                   polygon(((9,12),(13,8),(15,10),(11,14),(8,15)),GOLD)],
    "tree-indent": [line(((2,4),(12,4)),1,GRAY),line(((6,8),(14,8)),1,BLUE),
                    line(((6,12),(14,12)),1,BLUE),polygon(((1,6),(1,11),(5,8.5)),GREEN)],
    "tree-outdent": [line(((6,4),(14,4)),1,GRAY),line(((2,8),(12,8)),1,BLUE),
                     line(((2,12),(12,12)),1,BLUE),polygon(((14,6),(14,11),(10,8.5)),GREEN)],
    "class-splitter": [rect(1,2,6,14,PAPER),outline(1,2,6,14,.8,INK),rect(7,2,9,14,BLUE),
                       rect(10,2,15,14,PAPER),outline(10,2,15,14,.8,INK),
                       line(((3,8),(13,8)),.8,INK),polygon(((2,8),(4,6),(4,10)),INK),
                       polygon(((14,8),(12,6),(12,10)),INK)],
    "class-statusbar": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,9,14,13,GRAY),outline(2,9,14,13,.6,BLUE),line(((6,9),(6,13)),.6,INK),line(((10,9),(10,13)),.6,INK),rect(3,10,5,12,GREEN),line(((11,11),(13,11)),.7,BLUE)],
    "class-image-list": [rect(1,1,15,15,PAPER),outline(1,1,15,15,1,INK),rect(3,3,7,7,BLUE),rect(9,3,13,7,GOLD),rect(3,9,7,13,GREEN),rect(9,9,13,13,RED)],
    "class-main-menu": [rect(1,2,15,6,PAPER),outline(1,2,15,6,1,INK),rect(2,3,6,5,BLUE),rect(2,6,11,14,PAPER),outline(2,6,11,14,1,INK),line(((4,9),(9,9)),1,BLUE),line(((4,12),(9,12)),1,GRAY)],
    "class-menu-item": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),polygon(((3,6),(3,10),(6,8)),GREEN),line(((8,8),(12,8)),1,BLUE)],
    "class-menu-separator": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),line(((3,8),(13,8)),1,GRAY)],
    "class-menu-submenu": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),line(((3,8),(8,8)),1,BLUE),polygon(((11,6),(11,10),(14,8)),INK)],
})

def ring(cx, cy, r, width, color):
    return line(tuple((cx+r*math.cos(a*math.pi/8),cy+r*math.sin(a*math.pi/8)) for a in range(17)), width, color)

ART.update({
    "edit-cut": [line(((5.5,1.5),(10.5,9.5)),1,COMMAND_INK),line(((10.5,1.5),(5.5,9.5)),1,COMMAND_INK),
                 ring(4.5,12,2,1,COMMAND_INK),ring(11.5,12,2,1,COMMAND_INK)],
    "edit-copy": sheet(1,1,10,12) + sheet(6,5,15,15) +
                 [rect(8,8,13,9,COMMAND_INK),rect(8,10,13,11,COMMAND_INK),rect(8,12,11,13,COMMAND_INK)],
    "edit-paste": [rect(2,2,12,15,COMMAND_FOLDER_SHADE),rect(4,1,10,4,COMMAND_INK),rect(6,2,8,3,COMMAND_FILL)] +
                  sheet(7,6,15,15) + [rect(9,9,13,10,COMMAND_INK),rect(9,11,13,12,COMMAND_INK)],
})

# Inspector view switches drawn pixel by pixel at 16 px: grouped rows under
# two group boxes, an A-Z sort with a down arrow, a property sheet and an
# event bolt.
def pixels(rows, colors):
    """One rectangle per run of equal pixels; '.' leaves a pixel empty."""
    art = []
    for y, row in enumerate(rows):
        x = 0
        while x < len(row):
            key = row[x]
            end = x
            while end < len(row) and row[end] == key:
                end += 1
            if key != ".":
                art.append(rect(x, y, end, y + 1, colors[key]))
            x = end
    return art

INSPECTOR_COLORS = {"#": COMMAND_INK, "w": COMMAND_PAPER, "b": COMMAND_BLUE, "g": (190, 190, 190),
                    "y": (232, 160, 20)}
ART.update({
    "inspector-categorized": pixels((
        "................",
        "................",
        ".#####.#####.##.",
        ".##w##..........",
        ".#www#.#####.##.",
        ".##w##..........",
        ".#####.#####.##.",
        "................",
        ".......#####.##.",
        "................",
        ".#####.#####.##.",
        ".##w##..........",
        ".#www#.#####.##.",
        ".##w##..........",
        ".#####.#####.##.",
        "................"), INSPECTOR_COLORS),
    "inspector-alphabetical": pixels((
        "................",
        "...#......bb....",
        "..#.#.....bb....",
        "..#.#.....bb....",
        ".#...#....bb....",
        ".#####....bb....",
        ".#...#....bb....",
        "..........bb....",
        "..........bb....",
        ".#####....bb....",
        "....#.....bb....",
        "...#...bbbbbbbb.",
        "..#.....bbbbbb..",
        ".#.......bbbb...",
        ".#####....bb....",
        "................"), INSPECTOR_COLORS),
    "inspector-properties": pixels((
        "................",
        "..############..",
        "..#wwwwwwwwww#..",
        "..#w##wgwbbbw#..",
        "..#wwwwgwwwww#..",
        "..#w###gwbbww#..",
        "..#wwwwgwwwww#..",
        "..#w##wgwbbbw#..",
        "..#wwwwgwwwww#..",
        "..#w###gwbbww#..",
        "..#wwwwgwwwww#..",
        "..#w##wgwbbbw#..",
        "..#wwwwgwwwww#..",
        "..#wwwwwwwwww#..",
        "..############..",
        "................"), INSPECTOR_COLORS),
    "inspector-events": pixels((
        "................",
        ".........yyyy...",
        "........yyyy....",
        ".......yyyy.....",
        "......yyyy......",
        ".....yyyy.......",
        "....yyyyyyyyy...",
        "....yyyyyyyy....",
        ".......yyyy.....",
        "......yyyy......",
        "......yyy.......",
        ".....yyy........",
        ".....yy.........",
        "....yy..........",
        "....y...........",
        "................"), INSPECTOR_COLORS),
})

ART["class-idle-timer"] = ART["class-timer"] + [rect(10, 9, 14, 15, GOLD), rect(10, 10, 11, 14, INK), rect(13, 10, 14, 14, INK)]

def inside(primitive, x, y):
    kind, data, _ = primitive
    if kind == "rect":
        x1,y1,x2,y2 = data
        return x1 <= x < x2 and y1 <= y < y2
    if kind == "polygon":
        return inside_polygon(data,x,y)
    points, width = data
    for (ax,ay),(bx,by) in zip(points,points[1:]):
        dx,dy = bx-ax,by-ay
        length = dx*dx+dy*dy
        t = max(0,min(1,((x-ax)*dx+(y-ay)*dy)/length)) if length else 0
        if math.hypot(x-ax-t*dx,y-ay-t*dy) <= width/2:
            return True
    return False

def dib(art, size):
    samples = 4
    pixels = bytearray()
    mask_stride = ((size + 31)//32)*4
    masks = bytearray()
    for py in range(size-1,-1,-1):
        mask = bytearray(mask_stride)
        for px in range(size):
            colors = []
            for sy in range(samples):
                for sx in range(samples):
                    x = (px+(sx+.5)/samples)*16/size
                    y = (py+(sy+.5)/samples)*16/size
                    color = None
                    for primitive in art:
                        if inside(primitive,x,y): color = primitive[2]
                    if color is not None: colors.append(color)
            alpha = (len(colors)*255 + samples*samples//2)//(samples*samples)
            if colors:
                r,g,b = ((sum(c[i] for c in colors)+len(colors)//2)//len(colors) for i in range(3))
            else:
                r=g=b=0; mask[px//8] |= 1 << (7-px%8)
            pixels.extend((b,g,r,alpha))
        masks.extend(mask)
    header = struct.pack("<IiiHHIIiiII",40,size,size*2,1,32,0,len(pixels),0,0,0,0)
    return header + pixels + masks

def icon(art):
    sizes = (16,24,32)
    images = [dib(art,size) for size in sizes]
    offset = 6+16*len(images)
    entries = []
    for size,image in zip(sizes,images):
        entries.append(struct.pack("<BBBBHHII",size,size,0,0,1,32,len(image),offset))
        offset += len(image)
    return struct.pack("<HHH",0,1,len(images))+b"".join(entries)+b"".join(images)

def png(art, size):
    data = dib(art, size)
    scan = bytearray()
    for y in range(size):
        scan.append(0)
        for x in range(size):
            at = 40+((size-1-y)*size+x)*4
            b,g,r,a = data[at:at+4]
            scan.extend((r,g,b,a))
    def chunk(name, body):
        return struct.pack(">I",len(body))+name+body+struct.pack(">I",zlib.crc32(name+body)&0xffffffff)
    return (b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",size,size,8,6,0,0,0))+
            chunk(b"IDAT",zlib.compress(scan,9))+chunk(b"IEND",b""))

def test_png_header():
    lines = ["// Original command-glyph primitives encoded as immutable 16x16 RGBA PNG fixtures.",
             "// Reproduce with tools/generate-command-icons.py --test-png-header tests/tree_png_fixtures.hpp.",
             "#pragma once","#include <array>","#include <cstdint>","namespace DclTests::TreePngFixtures {"]
    for symbol,name in (("Tree","class-tree-view"),("Node","class-tree-node"),("Images","class-image-list")):
        image = png(ART[name],16)
        lines.append(f"inline constexpr std::array<std::uint8_t,{len(image)}> {symbol}{{")
        for i in range(0,len(image),24):
            lines.append("    "+",".join(str(value) for value in image[i:i+24])+",")
        lines.append("};")
    lines.append("}")
    return "\n".join(lines)+"\n"

ART.update({
    "class-month-calendar": [rect(1,2,15,15,PAPER),outline(1,2,15,15,1,INK),rect(2,3,14,5,BLUE),rect(3,7,5,9,GRAY),rect(7,7,9,9,GRAY),rect(11,7,13,9,GRAY),rect(3,11,5,13,GRAY),rect(7,11,9,13,BLUE),rect(11,11,13,13,GRAY)],
    "class-date-time-picker": [rect(1,3,15,14,PAPER),outline(1,3,15,14,1,INK),rect(2,4,14,6,BLUE),rect(4,8,7,11,GRAY),polygon(((9,8),(13,8),(11,11)),INK)],
    "class-trackbar": [line(((2,7),(14,7)),1.5,GRAY),polygon(((7,3),(11,3),(11,10),(9,12),(7,10)),BLUE),outline(7,3,11,10,.6,INK),line(((3,10),(3,13)),.8,INK),line(((6,12),(6,14)),.8,INK),line(((12,12),(12,14)),.8,INK)],
    "class-progressbar": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),rect(3,6,10,10,GREEN),line(((6,6),(6,10)),.7,PAPER)],
    "class-updown": [rect(3,1,13,15,PAPER),outline(3,1,13,15,1,INK),line(((3,8),(13,8)),.7,GRAY),polygon(((5,6),(8,3),(11,6)),BLUE),polygon(((5,10),(8,13),(11,10)),BLUE)],
})

edit_frame = [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK)]
spin_frame = edit_frame + [line(((10,4),(10,12)),.8,GRAY),
    polygon(((11,7),(14,7),(12.5,5)),BLUE),polygon(((11,9),(14,9),(12.5,11)),BLUE)]
ART.update({
    "class-maskedit": edit_frame + [line(((5,6),(4,10)),1,BLUE),line(((8,6),(7,10)),1,BLUE),
        line(((3,7),(9,7)),.8,BLUE),line(((3,9),(9,9)),.8,BLUE),line(((10,10),(13,10)),1,GRAY)],
    "class-ipaddress": edit_frame + [rect(x,6,x+1,9,BLUE) for x in (3,6,9,12)]
        + [rect(x,9,x+1,10,INK) for x in (4,7,10)],
    "class-hotkey": [rect(1,3,15,13,GRAY),outline(1,3,15,13,1,INK),rect(3,5,13,11,PAPER),
        line(((5,7),(5,9),(7,9)),1,BLUE),line(((8,8),(11,8)),1,INK),line(((9.5,6.5),(9.5,9.5)),1,INK)],
    "class-labelededit": [rect(1,8,15,14,PAPER),outline(1,8,15,14,1,INK),line(((2,2.5),(8,2.5)),1.5,BLUE),
        line(((2,5),(6,5)),1,GRAY),line(((4,9.5),(4,12)),1,BLUE)],
    "class-pathedit": edit_frame + [line(((3,6),(3,10)),1,BLUE),line(((4,9),(6,9)),1,INK),
                       polygon(((7,6),(10,6),(11,7),(15,7),(15,13),(7,13)),INK),
                       rect(8,7,10,9,GOLD),rect(8,8,14,12,GOLD),line(((8,9),(14,9)),1,PAPER)],
    "class-buttonededit": edit_frame + [rect(9,4.5,14.5,11.5,GRAY),line(((9,4),(9,12)),1,INK),
        rect(10,8,11,9,INK),rect(12,8,13,9,INK),line(((4,6),(4,10)),1,BLUE)],
    "class-numericupdown": spin_frame + [line(((3,7),(4,6),(4,10)),1,INK),rect(5.5,9,6.5,10,BLUE),
        line(((7.5,6),(8.5,6),(8.5,10),(7.5,10),(7.5,6)),.7,INK)],
    "class-domainupdown": spin_frame + [line(((3,10),(5.5,6),(8,10)),1,BLUE),line(((4,8.5),(7,8.5)),.9,BLUE)],
})

ART.update({
    "class-coolbar": [rect(1,3,15,13,PAPER),outline(1,3,15,13,1,INK),
        rect(2,4,3,8,GRAY),rect(4,4,13,7,BLUE),rect(2,9,3,12,GRAY),rect(4,9,9,12,GREEN)],
    "class-controlbar": [outline(1,2,15,14,1,INK),line(((3,4),(3,7)),1,INK),rect(5,4,11,7,GOLD),
        line(((6,9),(6,12)),1,INK),rect(8,9,14,12,BLUE)],
    "class-categorypanelgroup": [outline(1,1,15,15,1,INK),rect(2,2,14,5,BLUE),rect(2,8,14,11,BLUE),
        line(((11,3),(12,4),(13,3)),.7,PAPER),line(((11,9),(12,10),(13,9)),.7,PAPER)],
    "class-categorypanel": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,7,BLUE),
        line(((10,6),(12,4),(14,6)),.9,PAPER),line(((4,10),(10,10)),1,GRAY)],
    "class-frame": [rect(4,1,14,12,GRAY),outline(4,1,14,12,.8,INK),rect(1,4,12,15,PAPER),
        outline(1,4,12,15,1,INK),rect(3,6,10,8,BLUE),rect(3,10,6,13,GREEN),rect(7,10,10,11,GRAY)],
    "class-notebook": [rect(3,2,14,13,GRAY),rect(2,3,13,14,PAPER),outline(2,3,13,14,1,INK),rect(3,5,5,12,BLUE)],
    "class-tabcontrol": [rect(1,5,15,14,PAPER),outline(1,5,15,14,1,INK),rect(2,2,7,6,BLUE),rect(8,3,13,5,GRAY)],
    "class-tabset": [rect(1,4,15,8,PAPER),line(((1,8),(15,8)),1,INK),polygon(((2,8),(7,8),(6,12),(3,12)),BLUE),rect(8,9,13,11,GRAY)],
    "class-docktabset": [outline(1,2,15,14,1,INK),rect(2,3,5,10,GRAY),rect(6,3,14,10,PAPER),rect(2,11,8,13,BLUE),rect(9,11,13,13,GREEN)],
    "class-flowpanel": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(3,4,7,7,BLUE),rect(8,4,13,7,GREEN),rect(3,9,10,12,BLUE)],
    "class-buttongroup": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(3,4,7,7,BLUE),rect(9,4,13,7,GRAY),rect(3,9,7,12,GRAY),rect(9,9,13,12,GREEN)],
    "class-ddeclientconv": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,GREEN),rect(3,4,13,5,INK),line(((4,10),(10,10),(8,8)),1,INK)],
    "class-ddeclientitem": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,GREEN),rect(3,3,13,6,GOLD),line(((4,10),(10,10),(8,8)),1,INK)],
    "class-ddeserverconv": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,BLUE),rect(3,4,13,5,INK),line(((12,10),(6,10),(8,8)),1,INK)],
    "class-ddeserveritem": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,BLUE),rect(3,3,13,6,GOLD),line(((12,10),(6,10),(8,8)),1,INK)],
    "class-gesturemanager": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,BLUE),line(((3,11),(6,7),(9,11),(13,7)),1.4,GREEN)],
    "class-gesturelistview": [rect(1,1,15,15,PAPER),outline(1,1,15,15,1,INK),line(((3,6),(5,3),(7,6)),1,BLUE),line(((3,10),(5,12),(7,9)),1,GREEN),rect(9,4,13,5,INK),rect(9,10,13,11,INK)],
    "class-gesturerecorder": [outline(1,2,15,14,1,INK),line(((2,11),(6,6),(9,10),(12,7)),1.5,BLUE),rect(11,3,14,6,RED)],
    "class-ribbon": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,6,6,BLUE),rect(7,4,11,6,GRAY),rect(3,8,6,12,GREEN),line(((8,8),(13,8)),1,INK),line(((8,11),(12,11)),1,GRAY)],
    "class-ribbonpage": [rect(1,5,15,14,PAPER),outline(1,5,15,14,1,INK),rect(2,2,8,6,BLUE),rect(10,3,14,5,GRAY),line(((3,9),(12,9)),1,BLUE)],
    "class-ribbongroup": [rect(1,3,15,14,PAPER),outline(1,3,15,14,1,INK),rect(3,5,7,10,GREEN),rect(8,5,13,7,BLUE),rect(8,8,13,10,GRAY),line(((4,12),(12,12)),1,INK)],
    "class-gesturepreview": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),line(((3,10),(6,6),(9,9),(13,5)),1,GRAY),polygon(((5,9),(5,13),(9,11)),GREEN)],
    "class-touchkeyboard": [rect(1,4,15,13,PAPER),outline(1,4,15,13,1,INK),rect(3,6,5,8,BLUE),rect(7,6,9,8,BLUE),rect(11,6,13,8,BLUE),rect(4,10,12,11,INK)],
    "class-edgebrowser": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,GREEN),
        polygon(((3,10),(6,7),(10,7),(13,9),(10,9),(7,11),(5,12)),BLUE),
        line(((7,11),(10,12),(13,11)),1,GREEN)],
    "class-webbrowser": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,BLUE),
        polygon(((8,6),(11,7),(12,10),(10,13),(6,13),(4,10),(5,7)),BLUE),
        line(((5,10),(11,10)),.7,PAPER),line(((8,6),(7,9),(7,11),(8,13)),.7,PAPER)],
    "class-comadmincatalog": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,BLUE),rect(3,6,5,8,GOLD),rect(3,10,5,12,GOLD),line(((7,7),(13,7)),1,INK),line(((7,11),(13,11)),1,INK)],
    "class-olecontainer": [rect(1,2,14,14,PAPER),outline(1,2,14,14,1,INK),rect(2,3,13,5,BLUE),polygon(((5,9),(9,6),(13,9),(9,13)),GOLD),line(((5,9),(9,10),(13,9)),1,INK)],
    "class-customizedlg": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,BLUE),rect(3,7,12,8,INK),rect(3,10,12,11,INK),rect(5,6,7,9,GOLD),rect(9,9,11,12,GREEN)],
    "class-actionmanager": [rect(2,2,13,13,PAPER),outline(2,2,13,13,1,INK),rect(4,4,10,6,BLUE),rect(4,8,10,10,GREEN),polygon(((10,6),(8,11),(11,11),(10,15),(15,9),(12,9)),GOLD)],
    "class-actionmainmenubar": [rect(1,3,15,8,PAPER),outline(1,3,15,8,1,INK),rect(2,4,6,7,BLUE),rect(7,4,10,7,GRAY),rect(2,8,10,14,GOLD),rect(3,10,8,11,INK)],
    "class-actiontoolbar": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),rect(3,6,6,10,GREEN),polygon(((7,10),(9,6),(11,10)),GOLD),rect(12,6,14,10,BLUE)],
    "class-popupactionbar": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,INK),rect(3,3,6,13,GOLD),rect(7,5,12,6,BLUE),rect(7,9,12,10,BLUE)],
    "class-standardcolormap": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,INK),rect(4,4,12,7,GRAY),rect(4,9,9,11,BLUE)],
    "class-xpcolormap": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,INK),rect(4,4,12,7,BLUE),rect(4,9,9,11,GOLD)],
    "class-twilightcolormap": [rect(2,2,14,14,INK),outline(2,2,14,14,1,INK),rect(4,4,12,7,GRAY),rect(4,9,9,11,PAPER)],
    "class-flatlightcolormap": [rect(2,2,14,14,PAPER),outline(2,2,14,14,1,GRAY),rect(4,4,12,7,BLUE),rect(4,9,9,11,GRAY)],
    "class-categorybuttons": [rect(1,2,15,14,PAPER),rect(1,2,15,5,BLUE),rect(3,6,7,9,GRAY),rect(9,6,13,9,GREEN),rect(1,11,15,14,BLUE)],
    "class-animate": [rect(1,2,15,14,INK),rect(3,5,13,11,BLUE),rect(3,3,5,4,PAPER),rect(7,3,9,4,PAPER),rect(11,3,13,4,PAPER),polygon(((6,6),(10,8),(6,10)),PAPER)],
    "class-mediaplayer": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),polygon(((3,6),(6,8),(3,10)),GREEN),rect(8,6,9,10,BLUE),rect(10,6,11,10,BLUE),rect(12,7,14,9,INK)],
    "class-headercontrol": [rect(1,4,15,12,PAPER),outline(1,4,15,12,1,INK),rect(2,5,7,7,BLUE),rect(8,5,14,7,GRAY),line(((7,5),(7,11)),1,INK)],
    "class-valuelisteditor": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,7,13,GRAY),line(((8,6),(13,6)),1,BLUE),line(((8,10),(12,10)),1,INK)],
    "class-trendgraph": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,GRAY),line(((2,11),(5,8),(7,10),(10,5),(12,7),(14,4)),1.3,BLUE)],
    "class-drawgrid": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,GRAY),rect(2,6,4,13,GRAY),line(((6,12),(9,7),(13,12)),1.4,BLUE)],
    "class-stringgrid": [rect(1,2,15,14,PAPER),outline(1,2,15,14,1,INK),rect(2,3,14,5,BLUE),rect(2,6,4,13,GRAY),line(((6,7),(12,7)),1,INK),line(((6,10),(10,10)),1,INK),line(((6,12),(13,12)),1,INK)],
    "class-gridpanel": [rect(1,2,15,14,PAPER),rect(2,3,7,8,BLUE),rect(8,9,14,13,GREEN),outline(1,2,15,14,1,INK),line(((7.5,2),(7.5,14)),1,INK),line(((1,8),(15,8)),1,INK)],
    "class-linklabel": [line(((2,10),(5,4),(7,10)),1.2,BLUE),line(((3,8),(6,8)),1,BLUE),line(((8,5),(8,10),(11,10),(12,8),(11,7),(8,7)),1,BLUE),line(((1,12),(14,12)),1,BLUE)],
    "class-richedit": [rect(2,1,14,15,PAPER),outline(2,1,14,15,1,INK),line(((4,7),(6,3),(8,7)),1.2,BLUE),line(((5,6),(7,6)),1,BLUE),line(((9,5),(12,5)),1,GRAY),line(((4,10),(12,10)),1,INK),line(((4,12),(10,12)),1,GRAY)],
    "class-colorbox": edit_frame + [rect(3,6,8,10,BLUE),polygon(((10,7),(14,7),(12,10)),INK)],
    "class-colorlistbox": [rect(1,1,15,15,PAPER),outline(1,1,15,15,1,INK),rect(3,3,7,7,BLUE),rect(3,9,7,13,GREEN),line(((9,5),(13,5)),1,INK),line(((9,11),(13,11)),1,INK)],
    "class-comboboxex": edit_frame + [rect(3,6,7,10,GREEN),line(((8,8),(10,8)),1,INK),polygon(((11,7),(14,7),(12.5,10)),INK)],
})

def dark_command_art(art):
    colors = {COMMAND_INK: (224, 224, 224), COMMAND_BLUE: (96, 205, 255),
              COMMAND_FILL: (50, 50, 53), COMMAND_PAPER: (65, 65, 68),
              COMMAND_GREEN: (127, 205, 114), COMMAND_RED: (250, 133, 129),
              INK: (215, 220, 225), BLUE: (96, 205, 255), GREEN: (127, 205, 114),
              PAPER: (62, 66, 70), RED: (250, 133, 129)}
    return [(kind, shape, colors.get(color, color)) for kind, shape, color in art]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,default=Path(__file__).resolve().parents[1]/"src/platform/windows/resources/icons")
    parser.add_argument("--test-png-header",type=Path,help="Emit the immutable Tree PNG test header instead of ICO files")
    args = parser.parse_args()
    if args.test_png_header:
        args.test_png_header.write_text(test_png_header(),encoding="utf-8")
        return
    args.output.mkdir(parents=True,exist_ok=True)
    definition = Path(__file__).resolve().parents[1] / "src/platform/windows/command_dark_glyphs.def"
    dark = re.findall(r'"([a-z0-9-]+)-dark[.]ico"', definition.read_text())
    for name in dark:
        (args.output/(name+"-dark.ico")).write_bytes(icon(dark_command_art(ART[name])))
    for name,art in ART.items():
        (args.output/(name+".ico")).write_bytes(icon(art))

if __name__ == "__main__":
    main()
