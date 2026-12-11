#pragma once
#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h missing: using secrets.example.h placeholders. Do not ship this build."
#include "secrets.example.h"
#endif
