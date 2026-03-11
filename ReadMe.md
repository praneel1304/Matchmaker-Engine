# Hybrid C++/Python Matchmaking Engine

A matchmaking system that offloads performance-critical logic to a C++ 
engine while using FastAPI for the web layer. The two communicate via 
pybind11 bindings — the C++ engine runs matchmaking at 125x the speed 
of an equivalent Python implementation.

## Architecture
```
┌─────────────────────────────────────────┐
│         FastAPI (Python)                │
│  • REST endpoints (join, status)        │
│  • WebSocket real-time notifications    │
│  • Pydantic request validation          │
│  • ThreadPoolExecutor (serialized C++)  │
└─────────────────┬───────────────────────┘
                  │ pybind11 bindings
┌─────────────────▼───────────────────────┐
│         C++ Core Engine                 │
│  • std::multimap MMR range queries      │
│  • Dynamic MMR expansion by wait time   │
│  • Snake draft team balancing           │
│  • Redis++ pipelined queue persistence  │
│  • shared_mutex concurrent reads        │
└─────────────────┬───────────────────────┘
                  │
┌─────────────────▼───────────────────────┐
│              Redis                      │
│  • Sorted set persistent queue          │
│  • Pipelined batch operations           │
│  • Queue survives server restart        │
└─────────────────────────────────────────┘
```

## Benchmark (50,000 players, ±150 MMR range)

| Implementation | Matchmaking Time | Speedup |
|---|---|---|
| Pure Python (O(n²) brute force) | 193.8s | 1x |
| C++ + Redis (O(log n) multimap) | 1.54s | 125x |

The Python implementation is a reasonable brute force — the gap 
comes from std::multimap's O(log n) range queries vs scanning every 
player on each iteration. Redis insertions are batched into a single 
pipeline per flush cycle to avoid N individual network round trips.

## Algorithm

**MMR Range Queries**
Players are stored in a `std::multimap<int, Player>` keyed by MMR.
Multimap was chosen over a priority queue because matchmaking requires 
range queries — find all players within ±150 MMR — not just extracting 
the top element. `lower_bound` and `upper_bound` give O(log n) range 
lookup without any additional data structure.

A secondary `unordered_map<string, int>` maps player ID → MMR.
Without it, removing a player by ID means scanning the entire queue — 
O(n). With it, removal is O(log n) via `equal_range`. The same map 
handles duplicate prevention at insertion time.

**Dynamic MMR Expansion**
A fixed MMR range starves players during off-peak hours. The range 
expands based on how long a player has been waiting:
- 0–30 seconds: ±150 MMR (tight, quality match)
- 30–60 seconds: ±250 MMR (loosening)
- 60+ seconds:   ±400 MMR (prioritize getting them into a game)

**Snake Draft Team Balancing**
Splitting the first 5 vs last 5 players by MMR creates systematically 
imbalanced teams. Instead, 10 eligible players are sorted by MMR and 
assigned by alternating picks — positions 0,2,4,6,8 go to team1 and 
1,3,5,7,9 go to team2. Both teams end up with nearly identical 
average MMR.

**Early Termination**
The original implementation built the full eligible vector before 
checking its size. At 50k players this caused O(n) copying per loop 
iteration. Adding a break at 10 players reduced matching time from 
4.4s to 1.5s — profiled and confirmed.

## Request Validation

Pydantic validates all incoming requests before they reach the C++ 
engine. Invalid MMR values, missing fields, and wrong types are 
rejected at the API layer with a 422 before C++ is ever involved.
```python
class PlayerRequest(BaseModel):
    id: str
    mmr: int = Field(ge=0, le=10000)
    region: str
```

## Real-Time Notifications

Players connect via WebSocket at `/ws/queue/{player_id}`.
A background heartbeat calls the C++ engine every 500ms and 
broadcasts results to matched players:
```json
{
  "event": "MATCH_FOUND",
  "team1": ["player1", "player3", "player5", "player7", "player9"],
  "team2": ["player2", "player4", "player6", "player8", "player10"]
}
```

A 40-second ping timeout handles silent disconnects — if a client 
stops sending pings the server removes the player from the queue 
and cleans up the WebSocket connection.

## API Endpoints

| Method | Endpoint | Description |
|---|---|---|
| GET | / | Server status and current queue size |
| POST | /join | Add player to matchmaking queue |
| WS | /ws/queue/{player_id} | Real-time match notifications |

FastAPI auto-generates interactive docs at `http://localhost:8000/docs`

## Redis Design

The in-memory `std::multimap` is the runtime source of truth — all 
matching runs against it for microsecond latency. Redis is the 
persistence layer. On restart, the engine hydrates the queue from 
Redis and resumes without data loss.

Insertions are buffered and flushed in a single pipeline to minimize 
round trips. `flush_buffer()` is called at the start of `find_matches` 
to ensure Redis is in sync before matching runs. Deletions after 
matching are pipelined in one batch execution.

**Known tradeoff:** A crash mid-deletion pipeline could leave ghost 
players in Redis on restart. The proper fix is an atomic Lua script 
for multi-key ZREM — all deletes succeed or none do. Left as a 
future improvement.

## Concurrency Design

The C++ engine uses `shared_mutex` — concurrent reads are allowed, 
writes are exclusive. `no_lock_remove_player` exists as a separate 
internal function to avoid deadlocking when `find_matches` needs to 
remove matched players while already holding `unique_lock`.

All C++ engine calls — REST endpoints, WebSocket disconnect cleanup, 
and the heartbeat — are routed through a single-worker 
`ThreadPoolExecutor`. This serializes access to the engine, ensuring 
no two coroutines invoke C++ simultaneously. Without this, concurrent 
FastAPI coroutines could call `add_player` and `find_matches` at the 
same time — both touching Redis, both modifying the in-memory queue. 
The executor acts as a logical mutex at the Python layer, 
complementing the `shared_mutex` inside C++.

Keeping the engine single-threaded is an intentional tradeoff. Redis 
is the bottleneck at scale, not CPU — adding threads without sharding 
Redis creates contention, not throughput. The natural next step would 
be separating player intake onto a lock-free queue with a dedicated 
matchmaking thread.

## Tech Stack

- **C++17** — core engine
- **pybind11** — Python/C++ bindings
- **redis-plus-plus** — C++ Redis client with pipeline support
- **FastAPI + Uvicorn** — async API layer
- **Pydantic** — request validation
- **CMake** — build system

## Build

Requires Linux or WSL2 (Ubuntu 22.04+)
```bash
# Install dependencies
sudo apt install build-essential cmake python3-dev redis-server pkg-config
pip3 install pybind11 fastapi uvicorn

# Build C++ extension
mkdir build && cd build
cmake .. && make
cd ..

# Start Redis
sudo service redis-server start

# Start server
cd api && uvicorn main:app --reload
```

## Roadmap

- [ ] Duo/trio queue — group slot filling is a knapsack variant, 
      finding combinations of group sizes that sum to exactly 10
- [ ] Multi-threaded engine with lock-free intake queue and 
      dedicated Redis I/O thread
- [ ] MMR decay for inactive players
- [ ] Horizontal scaling — Redis shared state already supports 
      multiple server instances, needs a load balancer layer