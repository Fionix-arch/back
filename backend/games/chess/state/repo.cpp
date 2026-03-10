#include "repo.h"

GameRepository &GameRepository::instance()
{
   static GameRepository repo;
   return repo;
}

bool GameRepository::create(GameState game)
{
   std::lock_guard<std::mutex> lock(mutex_);
   return games_.emplace(game.gameId, std::move(game)).second;
}

GameState* GameRepository::find(const std::string& gameId)
{
   std::lock_guard<std::mutex> lock(mutex_);
   auto it = games_.find(gameId);
   if(it == games_.end())
   {
      return nullptr;
   }
   return &it->second;
}

bool GameRepository::remove(const std::string& gameId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return games_.erase(gameId) > 0;
}

std::size_t GameRepository::size() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return games_.size();
}
