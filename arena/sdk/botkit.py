"""Helpers imported by act(obs) during local bot matches."""
from tideforge import data, roster, features, feature_names, train_mask, baselines

_query = None


def sites(kind, near=None, *, limit=8, radius=26, actor=None):
    """Known legal placement candidates, nearest first. Recheck actual results."""
    return _query("sites", dict(kind=kind, near=near, limit=limit, radius=radius, actor=actor))


def terrain(center=None, *, radius=10):
    return _query("terrain", dict(center=center, radius=radius))


def units(*, team="own", kind=None, ids=None, near=None, radius=None, limit=16, offset=0):
    return _query("units", dict(team=team, kind=kind, ids=ids, near=near, radius=radius, limit=limit, offset=offset))


def inspect(actor):
    return _query("inspect", dict(actor=actor))
