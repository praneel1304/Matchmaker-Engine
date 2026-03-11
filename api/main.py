from fastapi import FastAPI
import sys
import os
from models import PlayerRequest,MatchResponse
from typing import List
from manager import ConnectionManager
from fastapi import WebSocket,WebSocketDisconnect
import asyncio
from concurrent.futures import ThreadPoolExecutor
# Path to the compiled C++ module
sys.path.append(os.path.abspath("../build"))
import matchmaker_engine

app = FastAPI()

engine = matchmaker_engine.MatchmakingEngine()
manager = ConnectionManager()
executor = ThreadPoolExecutor(max_workers=1) # this to make c++ run one at a time if different post calls run at once they can ping redis at the same time
async def run_cpp(func, *args):
    loop = asyncio.get_event_loop()
    return await loop.run_in_executor(executor, func, *args)

@app.get("/")
@app.get("/")
async def read_root():
    size = await run_cpp(engine.queue_size)
    return {
        "status": "online",
        "queue_size": size
    }

@app.post("/join")
async def join_queue(player: PlayerRequest):  # make async
    await run_cpp(engine.add_player, player.id, player.mmr, player.region)
    size = await run_cpp(engine.queue_size)
    return {"status": "success", "player_id": player.id, "current_queue": size}

@app.websocket("/ws/queue/{player_id}")
async def ws_endpoint(player_id:str,websocket:WebSocket):
    await manager.connect(player_id,websocket)
    try:
        while(True):
            try:
                data = await asyncio.wait_for( websocket.receive_text(),timeout=40.0) 
                if data == "ping":
                    continue# expects a ping from player side every 40 seconds to handle network loss
            except asyncio.TimeoutError:
                print(f"Player {player_id} timed out. Removing from queue.")
                break 
    except WebSocketDisconnect:#error when connection closed
         print(f"Player {player_id} removed from system.")

    finally:
        manager.disconnect(player_id)
        await run_cpp(engine.remove_player, player_id)
       
async def heartbeat():
    while True:
        matches = await run_cpp(engine.find_matches)  # non-blocking
        for m in matches:
            match_payload = {
                "event": "MATCH_FOUND",
                "team1": [p.id for p in m.team1],
                "team2": [p.id for p in m.team2],
            }
            all_players = m.team1 + m.team2
            for player in all_players:
                await manager.send_personal_message(match_payload, player.id)
        await asyncio.sleep(0.5)
@app.on_event("startup")
async def startup_event():
    asyncio.create_task(heartbeat())