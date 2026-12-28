from lab import *
import random
from gambit import BOOK


def scenarios(seed, n):
    rng = random.Random(seed)
    books = list(BOOK)
    for j in range(n):
        if j % len(books) == 0:
            rng.shuffle(books)
        book = books[j % len(books)]
        start = rng.choice([0, 0, 6, 12, 23, 35, 49, 66, 89])
        if book in ("wall", "tech", "boom"):
            start += 32
        yield dict(
            module="gambit",
            params=dict(
                book=book,
                start=start,
                lane=rng.choice([0, 0, 0, 13, -14, 20, -19, 9]),
                objective=rng.choice(["mine", "mine", "yard", "power", "troops"]),
                home=rng.randrange(3),
                stance=rng.randrange(2),
            ),
        )


def matrix(root, tag, bot, pool, pairs=DEV, **kw):
    for arena, f in pairs:
        for i, rival in enumerate(pool):
            name = (
                rival if isinstance(rival, str) else rival["params"].get("book", rival.get("module", "Phoenix"))
            )
            yield dict(
                root=str(HERE / "runs" / root),
                tag=f"{tag}_{arena}_{f}_{i:03d}",
                bot=bot,
                rival=rival,
                map=arena,
                f=f,
                other=name,
                **kw,
            )


if __name__ == "__main__":
    rivals = list(scenarios(9236, 44))
    jobs0 = list(matrix("opening", "old", "Breaker", rivals, limit=720))
    for delay in (20, 40, 60):
        jobs0 += list(
            matrix(
                "delays",
                str(delay),
                "Breaker",
                ["Breaker", "rush", "harbor", "Nomad", "Roller", "impossible_full"],
                limit=900,
                delay=delay,
            )
        )
    games = series(jobs0, 7, False)
    print(Counter((v["job"].get("delay", 0), v["result"]) for v in games))
