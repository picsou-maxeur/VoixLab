#!/usr/bin/env python3
"""Fabrique dpdfnet2_48k.bin (les poids lus par Source/audio/NoiseNet.cpp) à partir du modèle officiel.

    pip install onnx numpy
    python convert.py dpdfnet2_48khz_hr.onnx dpdfnet2_48k.bin

Modèle : DPDFNet-2 48 kHz haute résolution, Ceva Inc. (https://github.com/ceva-ip/DPDFNet), licence Apache 2.0.
Rien n'est réentraîné : les poids sont seulement rangés dans l'ordre du calcul et écrits en 16 bits (float16).
"""
import sys
import numpy as np
import onnx
from onnx import numpy_helper

model = onnx.load(sys.argv[1])
meta = {p.key: p.value for p in model.metadata_props}
W = {i.name: numpy_helper.to_array(i).astype(np.float64) for i in model.graph.initializer}
used, out = set(), []


def get(name):
    used.add(name)
    return W[name]


def inputs(node_name):
    """Noms des entrées d'un nœud du graphe (les poids fusionnés avec leur normalisation n'ont pas de nom clair)."""
    return next(n for n in model.graph.node if n.name == "/model/" + node_name).input


def raw(a):
    """Vecteur complété par des zéros jusqu'à un multiple de 16."""
    a = np.asarray(a, np.float64).reshape(-1)
    out.append(np.pad(a, (0, -a.size % 16)))


def dense(w, b):
    """Matrice [sorties][entrées] rangée par panneaux de 16 sorties, puis les décalages."""
    rows = -w.shape[0] % 16
    w = np.pad(w, ((0, rows), (0, 0)))
    for p in range(0, w.shape[0], 16):
        out.append(w[p:p + 16].T.reshape(-1))
    raw(np.zeros(w.shape[0]) if b is None else b)


def grouped(prefix, groups):
    for g in range(groups):
        dense(get(f"model.{prefix}.layers.{g}.weight"), get(f"model.{prefix}.layers.{g}.bias"))


def pointwise(node):
    _, w, b = inputs(node)
    return get(w)[:, :, 0, 0], get(b)


def depthwise(name):
    """[canaux][1][1][3] -> 3 lignes de 64 canaux."""
    raw(get(name)[:, 0, 0, :].T)


def gru_cell(prefix):
    for part in ("ih", "hh"):
        dense(get(f"model.{prefix}.grucell.weight_{part}"), get(f"model.{prefix}.grucell.bias_{part}"))


def gru_both_ways(node):
    """GRU aller-retour sur les fréquences : ONNX range ses portes z, r, n ; on les remet en r, z, n."""
    names = inputs(node)
    w, r, b = (get(names[i]) for i in (1, 2, 3))
    units = r.shape[2]
    order = np.concatenate([np.arange(units, 2 * units), np.arange(units), np.arange(2 * units, 3 * units)])
    for d in range(2):
        dense(w[d][order], b[d][:3 * units][order])
        dense(r[d][order], b[d][3 * units:][order])


def dual_path(prefix):
    for k in range(2):
        block = f"enc.{prefix}.blocks.{k}"
        node = block.replace(".blocks.", "/blocks.").replace("enc.", "enc/")
        gru_both_ways(f"{node}/intra_gru/GRU")
        dense(get(inputs(f"{node}/fc_intra/MatMul")[1]).T, get(f"model.{block}.fc_intra.bias"))
        raw(get(f"model.{block}.ln_intra.weight")); raw(get(f"model.{block}.ln_intra.bias"))
        gru_cell(f"{block}.inter_gru")
        dense(get(f"model.{block}.fc_inter.weight"), get(f"model.{block}.fc_inter.bias"))
        raw(get(f"model.{block}.ln_inter.weight")); raw(get(f"model.{block}.ln_inter.bias"))


# --- Normalisation des entrées
raw([float(v) for v in meta["erb_norm_init"].split(",")])
raw([float(v) for v in meta["spec_norm_init"].split(",")])

# --- Encodeur : branche « niveau » (toute la bande)
_, w, b = inputs("enc/erb_conv0/erb_conv0.1/Conv")
dense(get(w)[:, 0].reshape(64, 9), get(b))
for k in (1, 2, 3):
    depthwise(f"model.enc.erb_conv{k}.0.weight")
    dense(*pointwise(f"enc/erb_conv{k}/erb_conv{k}.1/Conv"))
dual_path("dprnn_erb")

# --- Encodeur : branche « phase » (0 à 4,8 kHz). Convolution groupée et mélange fondus en une seule matrice.
w, b = pointwise("enc/df_conv0/df_conv0.2/Conv")
split = np.zeros((64, 18))
split[:32, :9] = get("model.enc.df_conv0.1.convs.0.weight")[:, 0].reshape(32, 9)
split[32:, 9:] = get("model.enc.df_conv0.1.convs.1.weight")[:, 0].reshape(32, 9)
dense(w @ split, b)
depthwise("model.enc.df_conv1.0.weight")
dense(*pointwise("enc/df_conv1/df_conv1.1/Conv"))
dual_path("dprnn_df")

# --- Résumé de la trame
grouped("enc.df_fc_emb.0", 32)
grouped("enc.erb_fc_emb.0", 32)
grouped("enc.emb_gru.linear_in.0", 16)
gru_cell("enc.emb_gru.gru.0")
grouped("enc.emb_gru.linear_out.0", 16)

# --- Décodeur du masque
grouped("erb_dec.emb_gru.linear_in.0", 16)
gru_cell("erb_dec.emb_gru.gru.0")
gru_cell("erb_dec.emb_gru.gru.1")
grouped("erb_dec.emb_gru.linear_out.0", 16)
grouped("erb_dec.erb_fc_emb.0", 32)
for k, ups in ((3, 2), (2, 2), (1, 3)):
    _, w, b = inputs(f"erb_dec/conv{k}p/conv{k}p.0/Conv")
    raw(get(w)); raw(get(b))
    for u in range(ups):
        depthwise(f"model.erb_dec.convt{k}.0.convs.{u}.weight")
    dense(*pointwise(f"erb_dec/convt{k}/convt{k}.1/Conv"))
_, w, b = inputs("erb_dec/conv0p/conv0p.0/Conv")
raw(get(w)); raw(get(b))
_, w, b = inputs("erb_dec/conv0_out/conv0_out.0/Conv")
raw(get(w)[0, :, 0, :].T); raw(get(b))

# --- Décodeur du filtre profond
grouped("df_dec.df_gru.linear_in.0", 8)
gru_cell("df_dec.df_gru.gru.0")
gru_cell("df_dec.df_gru.gru.1")
grouped("df_dec.df_skip", 16)
w, b = pointwise("df_dec/df_convp/df_convp.2/Conv")
split = np.zeros((10, 5, 64))
split[:5, :, :32] = get("model.df_dec.df_convp.1.convs.0.weight")[..., 0].transpose(0, 2, 1)
split[5:, :, 32:] = get("model.df_dec.df_convp.1.convs.1.weight")[..., 0].transpose(0, 2, 1)
dense(w @ split.reshape(10, 320), b)
grouped("df_dec.df_out.0", 16)

left = set(W) - used - {"wnorm", "inv_wnorm"}
assert not left, f"poids oubliés : {sorted(left)}"
data = np.concatenate(out).astype("<f2")
assert np.isfinite(data).all()
data.tofile(sys.argv[2])
print(f"{sys.argv[2]} : {data.size} valeurs, {data.nbytes} octets")
