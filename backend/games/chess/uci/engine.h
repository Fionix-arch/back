#include <cstdio>
#include <memory>
#include <string>
#include <vector>

class UciEngine
{
private:
   std::string enginePath_;
   bool started_{false};
   FILE* pipe_{nullptr};

   void ensureStarted() const;
   void send(const std::string &cmd);
   std::string readLine();
   void waitForExact(const std::string &token);
   std::string waitBestMove();

public:
   explicit UciEngine(std::string enginePath);
   ~UciEngine();

   void start();
   void stop();

   void newGame();
   void setOption(const std::string &name, const std::string &value);
   void setPositionStartpos(const std::vector<std::string> &moves);
   std::string bestMoveByMoveTime(int ms);

};
