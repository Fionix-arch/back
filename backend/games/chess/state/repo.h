#include "state.h"

#include <mutex>
#include <string>
#include <unordered_map>

class GameRepository
{
private:
   GameRepository() = default;

   mutable std::mutex mutex_;
   std::unordered_map<std::string, GameState> games_;

public:
   static GameRepository& instance();

   bool create(GameState game);
   GameState *find(const std::string &gameId);
   bool remove(const std::string &gameId);
   std::size_t size() const;

};
