import sys
import time
import os
import random

# path to the compiled C++ module
sys.path.append(os.path.abspath("./build"))
import matchmaker_engine


class PythonMatchmaker:
    def __init__(self):
        self.queue = []

    def add_player(self, player_id, mmr):
        self.queue.append({"id": player_id, "mmr": mmr})

    def find_matches(self, mmr_range=150):
        matches = []
        matched_indices = set() # theres no multimaps in python u have to brute force
        for i in range(len(self.queue)):
            if i in matched_indices: continue
            
            current_player = self.queue[i]
            eligible = [current_player]
            
            for j in range(i + 1, len(self.queue)):
                if j in matched_indices: continue
                if abs(self.queue[j]["mmr"] - current_player["mmr"]) <= mmr_range:
                    eligible.append(self.queue[j])
                    if len(eligible) == 10: break
            
            if len(eligible) == 10:
                matches.append(eligible)
                for player in eligible:
                    for idx, p in enumerate(self.queue):
                        if p["id"] == player["id"]:
                            matched_indices.add(idx)
        
        self.queue = [p for i, p in enumerate(self.queue) if i not in matched_indices]
        return matches

NUM_PLAYERS =  50000 
engine = matchmaker_engine.MatchmakingEngine()
py_engine = PythonMatchmaker()

test_data = [{"id": f"p_{i}", "mmr": random.randint(1000, 3000)} for i in range(NUM_PLAYERS)]

#  C++ BENCHMARK 
print(f"Benchmarking C++ Engine with {NUM_PLAYERS} players...")
start_cpp = time.time()
for p in test_data:
    engine.add_player(p["id"], p["mmr"], "Region")
insert_end_cpp = time.time()

start_match_cpp = time.time()
matches = engine.find_matches(150)
match_end_cpp = time.time()

cpp_match_time = match_end_cpp - start_match_cpp
print(f"C++ Insertion: {insert_end_cpp - start_cpp:.4f}s")
print(f"C++ Matchmaking: {cpp_match_time:.4f}s")
print(f"Matches Found: {len(matches)}")
print(f"Remaining Queue: {engine.queue_size()}")

#PYTHON BENCHMARK 
print(f"\nBenchmarking Python with {NUM_PLAYERS} players...")
start_py = time.time()
for p in test_data:
    py_engine.add_player(p["id"], p["mmr"])
insert_end_py = time.time()

start_match_py = time.time()
py_matches = py_engine.find_matches(150)
match_end_py = time.time()

py_match_time = match_end_py - start_match_py
print(f"Python Insertion: {insert_end_py - start_py:.4f}s")
print(f"Python Matchmaking: {py_match_time:.4f}s")


if cpp_match_time > 0:
    print(f"\nSpeedup: {py_match_time / cpp_match_time:.1f}x faster")