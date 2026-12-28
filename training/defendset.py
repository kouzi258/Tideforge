from explore import *


def pool():
    return json.loads((HERE / "red.json").read_text("utf8")) + ["Breaker", "rush", "harbor", "Roller", "Nomad"]


def challenging(root, name, bot, indices=None, pairs=DEV, **opts):
    return [
        j
        for j in matrix(root, name, bot, pool(), pairs, limit=720, **opts)
        if indices is None or int(j["tag"][-3:]) in indices
    ]


if __name__ == "__main__":
    entries = challenging("hard_set", "old", "Breaker")
    entries += challenging(
        "hard_stress", "old", "Breaker", [0, 3, 5, 7, 11, 15, 16, 19, 24, 25, 26, 27], delay=30
    )
    series(entries, 7, False)
