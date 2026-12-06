#!/usr/bin/env python3
"""Confronta le segnature scacchistiche prima e dopo JL. Richiede NumPy."""
import argparse
from collections import Counter
import csv
from pathlib import Path

import numpy as np


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archivio", type=Path, default=Path("data/dataset/scacchi_codificato"))
    parser.add_argument("--id", default="Yg006qwa")
    parser.add_argument("--semimossa", type=int, default=8)
    parser.add_argument("--raggio", type=int, default=4)
    parser.add_argument("--k", type=int, default=128)
    parser.add_argument("--seme", type=int, default=53)
    parser.add_argument("--soglia-jl", type=float, default=8.9, help="Soglia sulla distanza JL al quadrato")
    parser.add_argument("--epsilon", type=float, default=0.10)
    parser.add_argument("--dettaglio", type=Path, help="CSV delle partite presenti in almeno uno dei risultati")
    p = parser.parse_args()
    if not (0 <= p.raggio <= 64 and 1 <= p.k <= 832 and p.seme >= 0 and
            np.isfinite(p.soglia_jl) and p.soglia_jl >= 0 and 0 < p.epsilon < 1):
        parser.error("Parametri di proiezione o ricerca fuori intervallo.")

    with (p.archivio / "partite.csv").open(newline="", encoding="utf-8") as file:
        games = list(csv.DictReader(file))
    boards = np.memmap(p.archivio / "X.u8", dtype="uint8", mode="r").reshape(-1, 64)
    states = np.memmap(p.archivio / "stato.u8", dtype="uint8", mode="r").reshape(-1, 3)
    starts = np.array([int(g["riga_iniziale"]) for g in games], dtype=np.int64)
    lengths = np.array([int(g["numero_righe"]) for g in games], dtype=np.int64)
    ends = starts + lengths
    if (len(boards) != len(states) or not len(games) or starts[0] != 0 or
            (lengths <= 0).any() or ends[-1] != len(boards) or
            not np.array_equal(ends[:-1], starts[1:])):
        parser.error("Indice e file binari incompatibili.")
    query_game = next((i for i, g in enumerate(games) if g["id"] == p.id), None)
    if query_game is None:
        parser.error(f"ID partita assente: {p.id}")
    if not 0 <= p.semimossa < lengths[query_game]:
        parser.error(f"Ultima semimossa disponibile: {lengths[query_game] - 1}")
    query = starts[query_game] + p.semimossa

    # Stessi filtri in entrambe le ricerche. La partita della query è esclusa.
    rows = np.flatnonzero(np.all(states == states[query], axis=1))
    rows = rows[(rows < starts[query_game]) | (rows >= ends[query_game])]
    game_ids = np.searchsorted(starts, rows, side="right") - 1
    best_original = np.full(len(games), 65)
    best_jl = np.full(len(games), np.inf)
    violations = 0

    # Ogni riga di questa tabella contiene una colonna della matrice A.
    columns = np.random.default_rng(p.seme).standard_normal((832, p.k), dtype=np.float32)
    columns /= np.float32(np.sqrt(p.k))
    offsets = 13 * np.arange(64)
    projected_query = columns[offsets + boards[query]].sum(axis=0)
    for begin in range(0, len(rows), 1024):
        stop = begin + 1024
        block = boards[rows[begin:stop]]
        originals = np.count_nonzero(block != boards[query], axis=1)
        projected = columns[offsets + block].sum(axis=1)
        difference = projected - projected_query
        squared = np.sum(difference * difference, axis=1)
        d2 = 2 * originals
        violations += np.count_nonzero(np.abs(squared - d2) > p.epsilon * d2)
        np.minimum.at(best_original, game_ids[begin:stop], originals)
        np.minimum.at(best_jl, game_ids[begin:stop], squared)

    original = best_original <= p.raggio
    jl = best_jl <= p.soglia_jl
    a = Counter(g["esito"] for i, g in enumerate(games) if original[i])
    b = Counter(g["esito"] for i, g in enumerate(games) if jl[i])
    na, nb = int(original.sum()), int(jl.sum())
    print(f"Query {p.id}, semimossa {p.semimossa} | M={len(rows)}")
    print(f"k={p.k}, seme={p.seme}, raggio={p.raggio}, soglia JL D²={p.soglia_jl:g}")
    print(f"Originale: {na} partite | B/N/P = {tuple(a[t] for t in 'BNP')}")
    print(f"JL:        {nb} partite | B/N/P = {tuple(b[t] for t in 'BNP')}")
    print(f"Comuni={np.count_nonzero(original & jl)} | Entrate={np.count_nonzero(jl & ~original)}"
          f" | Uscite={np.count_nonzero(original & ~jl)}")
    if na and nb:
        delta = [100 * (b[t] / nb - a[t] / na) for t in "BNP"]
        print("Scarto in punti percentuali B/N/P: " + " / ".join(f"{d:+.3f}" for d in delta))
        print(f"Scarto massimo: {max(map(abs, delta)):.3f} punti percentuali")
    else:
        print("Scarto delle quote indefinito: almeno una ricerca è vuota.")
    print(f"Violazioni query–istantanea a epsilon={p.epsilon:g}: {violations}/{len(rows)}")

    if p.dettaglio:
        with p.dettaglio.open("x", newline="", encoding="utf-8") as file:
            output = csv.writer(file)
            output.writerow(("id", "esito", "case_diverse_min", "d2_jl_min", "originale", "jl"))
            for i in np.flatnonzero(original | jl):
                output.writerow((games[i]["id"], games[i]["esito"], best_original[i],
                                 f"{best_jl[i]:.8f}", int(original[i]), int(jl[i])))
        print(f"Dettaglio: {p.dettaglio}")


if __name__ == "__main__":
    main()
