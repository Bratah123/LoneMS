#include "server/data_library.h"

#include <exception>
#include <string_view>

#include "util/log.h"

namespace lonems::server {

LibraryWorker::LibraryWorker(const std::string_view label)
    : label_(label), guard_(asio::make_work_guard(context_)), thread_([this] {
        while (true) {
          try {
            context_.run();
            return;
          } catch (const std::exception& exception) {
            util::LogError("{}: {}", label_, exception.what());
          }
        }
      }) {}

LibraryWorker::~LibraryWorker() { Stop(); }

void LibraryWorker::Stop() {
  guard_.reset();
  context_.stop();
  if (thread_.joinable()) {
    thread_.join();
  }
}

}  // namespace lonems::server
