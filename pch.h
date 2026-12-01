#pragma once

#include "framework.h"
#include "resource.h"

#include <atomic>
#include <memory>
#include <string>
#include <map>
#include <functional>
#include <algorithm>

#define SAFE_DELETE(p) do { if (p != nullptr) { delete p; p = nullptr; } } while (false)
