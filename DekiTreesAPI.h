#pragma once

// Defines only DEKI_TREES_API. Package headers include this rather than the
// package's entry point.

#ifdef DEKI_EDITOR
#ifdef _WIN32
#ifdef DEKI_TREES_EXPORTS
#define DEKI_TREES_API __declspec(dllexport)
#else
#define DEKI_TREES_API __declspec(dllimport)
#endif
#else
#define DEKI_TREES_API
#endif
#else
#define DEKI_TREES_API
#endif
