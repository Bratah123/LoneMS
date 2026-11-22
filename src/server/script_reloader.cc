#include "server/script_reloader.h"

#include <asio/post.hpp>
#include <memory>
#include <utility>

#include "script/script_library.h"
#include "server/data_library.h"

namespace lonems::server {

ScriptReloader::ScriptReloader(script::ScriptLibrary& library)
    : library_(library) {}

ScriptReloader::~ScriptReloader() = default;

void ScriptReloader::Subscribe(asio::io_context& context, Publish publish) {
  subscribers_.Add(context, std::move(publish));
}

void ScriptReloader::Reload(asio::io_context& reply_context, ReloadDone done) {
  worker_.Post([this, &reply_context, done = std::move(done)] mutable {
    const auto result =
        std::make_shared<script::ScriptLoadResult>(library_.Load());
    if (result->errors.empty()) {
      subscribers_.PostToAll(result->snapshot);
    }
    asio::post(reply_context,
               [result, done = std::move(done)] mutable { done(*result); });
  });
}

}  // namespace lonems::server
