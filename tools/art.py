#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The Trombone Trainer artwork as SVG: the logo (assets/logo.svg) and the parts the firmware moves.

A tenor trombone from the side, in centimetres: closed it is 115 cm long; the outer slide travels 51 cm to 7th
position (8.5 cm a position)."""
STEP = 8.5            # cm a position

DEFS = '''<defs>
<linearGradient id="tube" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff3c4"/><stop offset=".35" stop-color="#ffc93c"/><stop offset="1" stop-color="#9a5a00"/></linearGradient>
<linearGradient id="steel" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffffff"/><stop offset=".5" stop-color="#c3cfdb"/><stop offset="1" stop-color="#5c6b7c"/></linearGradient>
<linearGradient id="bell" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffd65a"/><stop offset=".25" stop-color="#fff6d0"/><stop offset=".55" stop-color="#ffb71f"/><stop offset="1" stop-color="#8a4b00"/></linearGradient>
<radialGradient id="night" cx=".42" cy=".38" r=".75"><stop offset="0" stop-color="#21407c"/><stop offset=".6" stop-color="#101d42"/><stop offset="1" stop-color="#070b1c"/></radialGradient>
<linearGradient id="ring" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fff0b0"/><stop offset=".5" stop-color="#ffb71f"/><stop offset="1" stop-color="#8a4b00"/></linearGradient>
</defs>'''


def body(w=2.0):
    """bell section and inner slide; x 0 = the back of the tuning slide, the bell looks to the right"""
    return f'''
<g fill="none" stroke-linecap="round">
 <path d="M34 17 H9 A7.5 7.5 0 0 1 9 2 H38" stroke="#6b3c00" stroke-width="{w+1.1}"/>
 <path d="M34 17 H9 A7.5 7.5 0 0 1 9 2 H38" stroke="#ffc12e" stroke-width="{w}"/>
 <path d="M34 16.5 H9 A7 7 0 0 1 3 13" stroke="#fff1bd" stroke-width="{w*.3}"/>
 <path d="M14 2.4 V16.6 M29 2.4 V16.6" stroke="#d79a1c" stroke-width="{w*.65}"/>
</g>
<path d="M37 .9 C52 .7 62 -.6 67.5 -9.5 L69 -9.5 L69 13.5 L67.5 13.5 C62 4.6 52 3.3 37 3.1 Z" fill="url(#bell)" stroke="#6b3c00" stroke-width=".5"/>
<ellipse cx="69" cy="2" rx="1.5" ry="11.7" fill="#ffe9a3" stroke="#8a4b00" stroke-width=".5"/>
<g stroke-linecap="butt" fill="none">
 <path d="M34 17 H108 M37 25 H108" stroke="#46535f" stroke-width="{w*.95}"/>
 <path d="M34 17 H108 M37 25 H108" stroke="#dbe4ec" stroke-width="{w*.55}"/>
 <path d="M39 16 V26" stroke="#ffc12e" stroke-width="{w*.9}" stroke-linecap="round"/>
</g>
<path d="M37 23.6 L31 22.6 V27.4 L37 26.4 Z" fill="url(#steel)" stroke="#46535f" stroke-width=".4"/>'''


def slide(w=2.0):
    """the outer slide in 1st position"""
    return f'''
<g fill="none" stroke-linecap="round">
 <path d="M45 17 H109 A4 4 0 0 1 109 25 H45" stroke="#6b3c00" stroke-width="{w+1.3}"/>
 <path d="M45 17 H109 A4 4 0 0 1 109 25 H45" stroke="#ffc12e" stroke-width="{w+.2}"/>
 <path d="M45 16.6 H109 M45 24.6 H109" stroke="#fff1bd" stroke-width="{w*.35}"/>
 <path d="M48 17 V25" stroke="#ffdf80" stroke-width="{w*.95}"/>
 <path d="M112.6 21 h1.6" stroke="#ffdf80" stroke-width="{w}"/>
</g>'''


def svg(w, h, inner, vb):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="{vb}">{DEFS}{inner}</svg>')


A, S, TX, TY = -33, 1.5, 27, 125       # the trombone in the logo: angle, px a cm, origin


def badge():
    """what stands still behind the trombone"""
    import math
    rays = ''.join(f'<path d="M120 96 L{120+150*math.cos(math.radians(a-2.2)):.1f} {96+150*math.sin(math.radians(a-2.2)):.1f} '
                   f'L{120+150*math.cos(math.radians(a+2.2)):.1f} {96+150*math.sin(math.radians(a+2.2)):.1f} Z"/>' for a in range(0, 360, 15))
    staff = ''.join(f'<path d="M28 {118+9*i} C80 {92+9*i} 150 {146+9*i} 212 {112+9*i}"/>' for i in range(5))
    return f'''
<clipPath id="c"><circle cx="120" cy="96" r="84"/></clipPath>
<circle cx="120" cy="96" r="91" fill="url(#ring)"/><circle cx="120" cy="96" r="86.5" fill="#050814"/>
<circle cx="120" cy="96" r="84" fill="url(#night)"/>
<g clip-path="url(#c)"><g fill="#4d74c9" opacity=".17">{rays}</g>
<g fill="none" stroke="#7fa4ee" stroke-width="1.1" opacity=".5">{staff}</g></g>'''


def words():
    f = "font-family='Barlow Semi Condensed' font-weight='700' text-anchor='middle'"
    return f'''
<text x="120" y="211" {f} font-size="33" letter-spacing="1.5" fill="#ffc93c">TROMBONE</text>
<text x="121" y="234" {f} font-size="21" letter-spacing="9.5" fill="#e9f0ff">TRAINER</text>'''


def placed(part):
    return f'<g transform="translate({TX} {TY}) rotate({A}) scale({S})">{part}</g>'


def logo(pos=3.0):
    import math
    d = (pos - 1) * STEP * S
    dx, dy = d * math.cos(math.radians(A)), d * math.sin(math.radians(A))
    return svg(960, 960, f'<rect width="240" height="240" rx="34" fill="#03050d"/>' + badge() + placed(body(2.6)) +
               f'<g transform="translate({dx:.2f} {dy:.2f})">{placed(slide(2.6))}</g>' + words(), "0 0 240 240")
