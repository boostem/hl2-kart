"""Writes Source maps (VMF) from Python. Standard library only.

- `geom`: vector maths and face planes.
- `brushes`: `Face` (one face's material, texture and lightmap settings) and the brush shapes.
- `vmf`: `Map`, which collects brushes and entities and writes the VMF.

Guide: docs/mapping-guide.md, "Generated maps". Used by ../kart_arena.py and ../kart_bg.py.
"""
from .brushes import NODRAW, SINK, SKY, TRIGGER, Face, smoothing_mask
from .geom import ccw, clockwise, cross, dot, sub
from .vmf import Map

__all__ = ["Face", "Map", "NODRAW", "SINK", "SKY", "TRIGGER", "ccw", "clockwise", "cross", "dot", "smoothing_mask",
           "sub"]
