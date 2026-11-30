"""Research MAKCU hardware and scientific publications for aiming simulation."""
import json, sys, re
from duckduckgo_search import DDGS

QUERIES = {
    "makcu": [
        "MAKCU hardware controller API mouse movement gaming",
        "MAKCU controller USB HID mouse emulation programming",
        "MAKCU device firmware serial communication protocol"
    ],
    "strokes_of_insight": [
        "Strokes of Insight user intent detection kinematic compression mouse cursor trails",
        "\"Strokes of Insight\" mouse cursor kinematics user intent detection"
    ],
    "sigma_lognormal": [
        "Plamondon sigma-lognormal model human motor rapid movement",
        "Plamondon 1995 sigma-lognormal model velocity profile handwriting",
        "sigma-lognormal model aiming movement superposition"
    ],
    "intermittent_control": [
        "Gawthrop Loram intermittent control human motor",
        "intermittent control theory sensorimotor discrete correction human movement",
        "\"Intermittent control\" motor corrections Gawthrop"
    ],
    "minimum_jerk": [
        "Flash Hogan 1985 minimum jerk model trajectory",
        "\"Minimum jerk\" model human arm movement reaching"
    ],
    "fitts_law_fps": [
        "Fitts law aiming first person shooter games speed accuracy",
        "Fitts law MT D W movement time FPS gaming targets"
    ],
    "signal_dependent_noise": [
        "Harris Wolpert 1998 signal dependent noise motor variability",
        "\"Signal-dependent noise\" motor command variability Harris Wolpert",
    ],
    "mouse_kinematics_fps": [
        "mouse cursor kinematics first person shooter aiming biomechanics",
        "human aiming behavior FPS game mouse movement analysis",
        "flick shot aiming technique biomechanics esports"
    ]
}

results = {}
for category, queries in QUERIES.items():
    cat_results = []
    for q in queries:
        try:
            res = list(DDGS().text(q, max_results=3))
            cat_results.append({"query": q, "results": [
                {"title": r["title"], "href": r["href"], "snippet": r["body"]}
                for r in res
            ]})
        except Exception as e:
            cat_results.append({"query": q, "error": str(e)})
    results[category] = cat_results
    print(f"[{category}] {len(cat_results)} queries done", file=sys.stderr)

print(json.dumps(results, indent=2))