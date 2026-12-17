#pragma once
#include "ui.hpp"
namespace pid {
constexpr const char *sceneNames[] = {"Night Shift", "Pine Lodge", "Cloud Garden", "Orbit"};
constexpr const char *sceneKeys[] = {"office", "lodge", "garden", "orbit"};
constexpr int sceneIndex(Scene scene) {
  return static_cast<int>(scene);
}
constexpr int sceneCount = sceneIndex(Scene::Count);
static_assert(sizeof(sceneKeys) / sizeof(*sceneKeys) == sceneCount);
static_assert(sizeof(sceneNames) / sizeof(*sceneNames) == sceneCount);

void lodge(Canvas &, unsigned tick, bool online, bool open);
void postcards(Canvas &, const App &);
void humanPortrait(Canvas &, int x, int y, int look, unsigned tick);
void mascot(Canvas &, int x, int y, int look, State, unsigned tick, int scale = 1);
void garden(Canvas &, const App &);
void orbit(Canvas &, const App &);
void nameplate(Canvas &, int x, int y, const Agent &, bool privacy);
void badge(Canvas &, int x, int y, State, unsigned tick);
} // namespace pid
