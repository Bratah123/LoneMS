#ifndef LONEMS_UTIL_FUNCTION_REF_H_
#define LONEMS_UTIL_FUNCTION_REF_H_

#include <memory>
#include <type_traits>
#include <utility>

namespace lonems::util {

template <typename Signature>
class FunctionRef;

// Views a callable without owning it. The callable outlives every call
template <typename Result, typename... Args>
class FunctionRef<Result(Args...)> {
 public:
  template <typename Callable>
    requires(std::is_class_v<Callable> &&
             std::is_invocable_r_v<Result, const Callable&, Args...>)
  // NOLINTNEXTLINE(*-explicit-constructor)
  FunctionRef(const Callable& callable)
      : callable_(std::addressof(callable)),
        invoke_([](const void* target, Args... args) -> Result {
          return (*static_cast<const Callable*>(target))(
              std::forward<Args>(args)...);
        }) {}

  Result operator()(Args... args) const {
    return invoke_(callable_, std::forward<Args>(args)...);
  }

 private:
  const void* callable_;
  Result (*invoke_)(const void*, Args...);
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_FUNCTION_REF_H_
