#pragma once

namespace minecraft_native {

// Synchronous window messages can re-enter the owner thread while one of our
// callbacks is using Win32. Shutdown may only run at the outermost boundary.
class OwnerCallback {
public:
    OwnerCallback() noexcept { ++depth_; }
    ~OwnerCallback() { --depth_; }
    OwnerCallback(const OwnerCallback&) = delete;
    OwnerCallback& operator=(const OwnerCallback&) = delete;
    static bool Active() noexcept { return depth_ != 0; }

private:
    static inline thread_local unsigned int depth_ = 0;
};

} // namespace minecraft_native
