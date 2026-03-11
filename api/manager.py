from fastapi import WebSocket
from typing import Dict

class ConnectionManager:
    def __init__(self):
        self.all_connecs: Dict[str, WebSocket] = {}
    async def connect(self,id,websocket:WebSocket):
        await websocket.accept()
        self.all_connecs[id] = websocket
    def disconnect(self,id:str):
        if id in self.all_connecs:
            del self.all_connecs[id]
    async def send_personal_message(self, message: dict, id: str):
        if id in self.all_connecs:
            websocket = self.all_connecs[id]
            await websocket.send_json(message)