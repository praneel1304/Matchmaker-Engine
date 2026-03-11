
#include "matchmaker.hpp"
#include <iostream>
#include <algorithm>
#include <unordered_set>
#include <chrono>
#include <mutex> 
#include <shared_mutex>
using namespace std;


    

void MatchmakingEngine::add_player(const string& id, int mmr, const string& region){
    unique_lock lock(engine_mutex);
    if (player_mmr_map_.count(id)) return;
    Player p(id, mmr, region);
    queue_.insert({mmr,p});
    player_mmr_map_.insert({id,mmr});
  buffer.push_back(p);
  if(buffer.size()>batch_size){
   flush_buffer();
  }
}
void MatchmakingEngine::flush_buffer() {
    if (buffer.empty()) return;
    
    auto pipe = redis_.pipeline();
    for (const auto& p :buffer) {
        pipe.zadd("match_queue", p.id, p.mmr);
    }
    pipe.exec();
    buffer.clear();
}
void MatchmakingEngine::remove_player(const string& id){
    unique_lock lock(engine_mutex);
   no_lock_remove_player(id);
    
}
//different functions to avoid deadlocks
void MatchmakingEngine::no_lock_remove_player(const string& id){
    
       auto it = player_mmr_map_.find(id);
    if (it == player_mmr_map_.end()) return;
    int mmr  = it->second; 
    auto range = queue_.equal_range(mmr); // Time complexity O(log N)
for(auto q_it = range.first;q_it != range.second;q_it++){
    if(q_it->second.id == id){
        queue_.erase(q_it);
        break;
    }
}

player_mmr_map_.erase(it);
    
}
int MatchmakingEngine::queue_size()const{
    shared_lock lock(engine_mutex);
    return queue_.size();
}
vector<Match> MatchmakingEngine::find_matches(int mmr_range ){
   
    unique_lock lock(engine_mutex);
     flush_buffer();//to add residual players to redis
    vector<Match> matches;
    unordered_set<string> matched_ids;
    auto now = chrono::steady_clock::now();
    for(auto it = queue_.begin();it!=queue_.end();it++){
       if(matched_ids.count(it->second.id)){
        continue;
       }
         auto wait_time = chrono::duration_cast<chrono::seconds>(now- it->second.join_time).count();
         int curr_range = 150;
        if (wait_time >= 60) curr_range = 400;
        else if (wait_time >= 30) curr_range = 250;
        int player_mmr = it->first;
        auto low  = queue_.lower_bound(player_mmr - curr_range);
        auto high = queue_.upper_bound(player_mmr + curr_range);
        vector<Player> eligible;
              
           for (auto jt = low; jt != high; ++jt) {
            if (!matched_ids.count(jt->second.id)) {
                eligible.push_back(jt->second);
                if (eligible.size() == 10) break;  
            }
            
        }
     
        if(eligible.size()>=10){
            eligible.resize(10);
              Match m1;
     
        for(int i = 0 ; i < 10 ; i ++){
            if(i&1){
                m1.team2.push_back(eligible[i]);
            }else{m1.team1.push_back(eligible[i]);}
            matched_ids.insert(eligible[i].id);
        }
        matches.push_back(m1);
        }
      

    }
      
    
  
if (!matched_ids.empty()) {
    auto pipe = redis_.pipeline();
    for (const auto& id : matched_ids) {
        no_lock_remove_player(id);
        pipe.zrem("match_queue", id);
    }
    pipe.exec();
}
    
    
    
    return matches;
  
}
