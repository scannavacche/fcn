#!/usr/bin/env python3
"""Codifica games.csv di Lichess. Richiede il pacchetto python-chess."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
from tempfile import TemporaryDirectory

import chess


CODES = ".PNBRQKpnbrqk"
RESULTS = {"white": "B", "black": "N", "draw": "P"}


def append_position(board, positions, state):
    row = bytearray(64)
    for color, base in ((chess.WHITE, 0), (chess.BLACK, 6)):
        for kind in chess.PIECE_TYPES:
            for square in board.pieces(kind, color):
                row[square] = base + kind
    positions.extend(row)
    castling = 0
    for bit, square in enumerate((chess.H1, chess.A1, chess.H8, chess.A8)):
        if board.castling_rights & chess.BB_SQUARES[square]:
            castling |= 1 << bit
    ep = board.ep_square if board.has_legal_en_passant() else 255
    state.extend((int(board.turn), castling, ep))


def encode_game(moves):
    board = chess.Board()
    positions, state = bytearray(), bytearray()
    append_position(board, positions, state)
    for san in moves.split():
        move = board.parse_san(san)
        if not move:
            raise ValueError(f"mossa nulla: {san}")
        board.push(move)
        append_position(board, positions, state)
    return positions, state


def encode(source, output):
    if output.exists():
        raise FileExistsError(f"Destinazione già esistente: {output}")
    games = rows = duplicates = rejected = 0
    seen = set()
    with TemporaryDirectory(prefix=".codifica-", dir=output.parent) as temp:
        staging = Path(temp) / "dataset"
        staging.mkdir()
        with (
            source.open(encoding="utf-8-sig", newline="") as src,
            (staging / "X.u8").open("wb") as positions_file,
            (staging / "stato.u8").open("wb") as state_file,
            (staging / "partite.csv").open("w", encoding="utf-8", newline="") as index,
            (staging / "scarti.csv").open("w", encoding="utf-8", newline="") as rejects,
        ):
            reader = csv.DictReader(src)
            if not {"id", "winner", "moves"}.issubset(reader.fieldnames or ()):
                raise ValueError("Il CSV deve contenere id, winner e moves")
            index_csv, reject_csv = csv.writer(index), csv.writer(rejects)
            index_csv.writerow(("id", "riga_iniziale", "numero_righe", "esito"))
            reject_csv.writerow(("id", "riga_csv", "motivo"))
            for game in reader:
                game_id = game["id"]
                if game_id in seen:
                    duplicates += 1
                    continue
                try:
                    if not game_id or not game["moves"] or game["winner"] not in RESULTS:
                        raise ValueError("ID, mosse o esito mancanti o non validi")
                    positions, state = encode_game(game["moves"])
                except ValueError as exc:
                    reject_csv.writerow((game_id, reader.line_num, str(exc)))
                    rejected += 1
                    continue
                count = len(positions) // 64
                positions_file.write(positions)
                state_file.write(state)
                index_csv.writerow((game_id, rows, count, RESULTS[game["winner"]]))
                seen.add(game_id)
                games += 1
                rows += count
        if not games:
            raise ValueError("Il CSV non contiene partite valide")
        with source.open("rb") as src:
            sha256 = hashlib.file_digest(src, "sha256").hexdigest()
        manifest = {
            "versione_formato": 1,
            "sorgente": source.name,
            "sha256_csv": sha256,
            "partite": games, "righe": rows, "duplicati_id": duplicates, "scarti": rejected,
            "X.u8": {"byte_per_riga": 64, "ordine": "a1,b1,...,h8", "codici": CODES},
            "stato.u8": {
                "byte_per_riga": 3,
                "turno": {"nero": 0, "bianco": 1},
                "bit_arrocco_dal_meno_significativo": ["bianco_corto", "bianco_lungo", "nero_corto", "nero_lungo"],
                "en_passant": "indice casa 0–63 se la cattura è legale, altrimenti 255",
            },
            "partite.csv": {"riga_iniziale_base": 0, "prima_riga_della_partita": "prima delle mosse"},
        }
        (staging / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        staging.rename(output)
    print(f"{games} partite, {rows} posizioni, {duplicates} ID ripetuti, {rejected} scarti")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sorgente", type=Path, nargs="?", default=Path("data/dataset/games.csv"))
    parser.add_argument("destinazione", type=Path, nargs="?", default=Path("data/dataset/scacchi_codificato"))
    args = parser.parse_args()
    encode(args.sorgente, args.destinazione)


if __name__ == "__main__":
    main()
