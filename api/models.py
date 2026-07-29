from pydantic import BaseModel,Field
from typing import List

class PlayerRequest(BaseModel):
    id : str
    mmr : int = Field(ge=0, le=10000) 
    region : str
    class Config:
        from_attributes = True ##looks for actual value at ID: and Mmr
class MatchResponse(BaseModel):
    team1: List[PlayerRequest]
    team2: List[PlayerRequest]

    class Config:
        from_attributes = True
