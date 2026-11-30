"""Visual role annotations in 640x360 coordinates; never used for training.

The latest clip is held out in its entirety. Only visible local body/equipment
and clearly visible other bodies are marked. Head AP is evaluated separately
on the existing fully annotated body/head test, not on these role-only labels.
"""
VIDEO='C:/Users/faniz/Videos/2026-11-29 21-08-19.mp4'
# second, local-player xyxy, other visible player bodies (xyxy)
FRAMES=[
 (2,(0,136,324,360),[]),
 (4,(0,142,324,360),[]),
 (6,(0,169,306,360),[]),
 (8,(163,165,302,360),[(314,155,340,214)]),
 (10,(187,163,311,360),[(328,127,347,179)]),
 (12,(164,129,296,360),[]),
 (14,(0,137,327,360),[]),
 (16,(180,143,291,360),[(329,154,350,196)]),
 (18,(185,177,325,360),[(292,125,318,203)]),
 (20,(54,156,302,360),[(286,160,324,256)]),
 (22,(176,179,310,360),[(309,161,341,256)]),
 (24,(0,131,323,360),[]),
 (26,(158,149,296,360),[(294,143,355,309)]),
 (28,(51,150,295,360),[]),
 (30,(55,150,303,360),[(301,147,339,255)]),
 (32,(53,150,305,360),[]),
 (34,(48,147,303,360),[(298,151,370,302)]),
]
