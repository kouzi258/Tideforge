"""Minimal action-masked linear classifier for production. Pure Python."""
from tideforge import feature_names, features, data, roster


def vector(obs):
    return [1.0, *features(obs)]


def dot(weights, x):
    return sum(w*y for w,y in zip(weights,x))


def choose(weights, x, legal):
    return max((kind for kind in weights if kind in legal),
               key=lambda kind:dot(weights[kind],x), default=None)


def pick(model, obs):
    # The bundled 0.11.5 production classifier is frozen. Its feature
    # vector did not change when last sightings were added to observations.
    current=data("constants")["version"]
    compatible={current,"0.11.5","0.11.6","0.11.7"} if current in ("0.11.6","0.11.7","0.11.8") else {current}
    if model["version"] not in compatible or model["features"]!=feature_names():
        raise ValueError("训练版本或特征顺序不匹配，请重新训练。")
    stats=roster(obs["faction"])
    busy={u["kind"] for u in obs["own"] if u.get("queue")}
    legal={k for k in obs["trainable"] if stats[k]["factory"] not in busy}
    return choose(model["weights"],vector(obs),legal)
