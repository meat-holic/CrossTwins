#pragma once
#include <BoardConfig.h>

#include <string>

#include "activities/UiListActivity.h"

// Read-only device information: detected hardware (device profile, display
// controller and panel, touch, frontlight, RTC, IMU), firmware version, MAC address, EEGO UID, and the SD card's
// size, used and free space. Rows are informational; activating one does nothing.
class AboutActivity final : public UiListActivity {
 public:
  explicit AboutActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // The Picco adds a panel row and the EEGO A4 a UID row.
  static constexpr int ITEM_COUNT = 14 + FREEINK_DEVICE_PICCO + FREEINK_DEVICE_EEGO_A4;
  static constexpr int WINDOWS31_MEMORY_ITEM_COUNT = 2;
  static constexpr int TOTAL_ITEM_COUNT = ITEM_COUNT + WINDOWS31_MEMORY_ITEM_COUNT;

  void onEnter() override;

 private:
  int listCount() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}
  const char* headerTitle() const override;
  void drawChrome() override;
  void drawFooter() override;

  std::string rowValues_[TOTAL_ITEM_COUNT];
  freeink::ui::ListItem rowItems_[TOTAL_ITEM_COUNT]{};
};
