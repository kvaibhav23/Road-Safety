"""Joins OpenStreetMap pieces of NH-19 near Fatehpur into one road for the Studio.
Run: python tools/make_road.py OVERPASS.json OUT.json     The query is in the output. Data (c) OpenStreetMap contributors, ODbL."""
import json, math, sys
w = [x for x in json.load(open(sys.argv[1]))["elements"] if x["type"] == "way"]
pt = lambda g: (round(g["lat"], 7), round(g["lon"], 7))
ways = [(x["id"], [pt(g) for g in x["geometry"]]) for x in w]
start = {}
for i, g in ways: start.setdefault(g[0], (i, g))
ends = {g[-1] for _, g in ways}
best = []
for i, g in ways:                                       # follow one-way pieces end to start, keep the longest chain
    if g[0] in ends: continue
    ids, line, cur = [i], list(g), g
    while cur[-1] in start and start[cur[-1]][0] not in ids:
        j, cur = start[cur[-1]]; ids.append(j); line += cur[1:]
    if len(line) > len(best[1]) if best else True: best = (ids, line)
ids, line = best
km = sum(math.dist(((a[1] - b[1]) * math.cos(math.radians(a[0])), a[0] - b[0]), (0, 0)) for a, b in zip(line, line[1:])) * 111.31949
json.dump({"name": "NH-19 near Fatehpur, Uttar Pradesh", "credit": "Road shape (c) OpenStreetMap contributors, Open Database License (ODbL)", "source": "https://www.openstreetmap.org",
           "query": 'way["highway"="trunk"]["ref"~"NH ?19"](25.83,80.70,26.02,80.98);out geom tags;', "way_ids": ids, "length_km": round(km, 2), "points": line}, open(sys.argv[2], "w"))
print(f"{len(ids)} pieces, {len(line)} points, {km:.1f} km")
