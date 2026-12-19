.balign 4
.global p3p_ui_palettes
p3p_ui_palettes:
    # background, highlight, heading, controls, desc_bg, border (RRGGBBAA).
    .word 0x112742ff, 0x2c6099ff, 0xffc449ff, 0xe4f3ffff, 0x09192cff, 0x5eb8f2ff # Male route
    .word 0x42152eff, 0x873460ff, 0xffde00ff, 0xfde8f2ff, 0x290b1cff, 0xff8ab8ff # Female route
