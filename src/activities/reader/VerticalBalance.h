#pragma once

struct VerticalBalanceOffsets {
  int standard = 0;
  int applied = 0;
};

constexpr VerticalBalanceOffsets calculateVerticalBalanceOffsets(const int viewportHeight, const int lineAdvance,
                                                                  const int lineContentHeight,
                                                                  const int conservativeContentBottom,
                                                                  const bool enabled = true) {
  if (viewportHeight <= 0 || lineAdvance <= 0 || lineContentHeight <= 0 || viewportHeight < lineContentHeight) {
    return {};
  }

  const int rowCount = 1 + (viewportHeight - lineContentHeight) / lineAdvance;
  const int remainder = viewportHeight - ((rowCount - 1) * lineAdvance + lineContentHeight);
  if (remainder < 0 || remainder >= lineAdvance) return {};

  const int standard = remainder / 2;
  const int maximumHalfStep = (lineAdvance - 1) / 2;
  if (standard < 0 || standard > maximumHalfStep) return {};

  if (!enabled || conservativeContentBottom < 0 || standard == 0) return {standard, 0};

  const int remainingHeight = viewportHeight - conservativeContentBottom;
  const int applied = remainingHeight <= 0 ? 0 : (remainingHeight < standard ? remainingHeight : standard);
  return {standard, applied};
}
