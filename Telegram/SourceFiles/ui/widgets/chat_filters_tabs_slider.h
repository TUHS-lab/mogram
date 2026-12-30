/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

<<<<<<< HEAD
#include "ui/unread_badge_paint.h"

#include <array>
||||||| 60af640e2f0c7633a0a09c40597081944d04e92f
#include "ui/unread_badge_paint.h"
=======
>>>>>>> 66bf9c30530435d94940a6d87860fb3fe4084e76
#include "ui/widgets/chat_filters_tabs_mode.h"
#include "ui/widgets/discrete_sliders.h"
#include "ui/filter_title_icon.h"
#include "ui/unread_badge_paint.h"

namespace style {
namespace internal {
class Icon;
} // namespace internal
struct SettingsSlider;
} // namespace style

namespace Ui {

class RpWidget;
class SettingsSlider;

class ChatsFiltersTabsReorder;

// Mogram: these IDs are stored in settings. Keep existing values stable.
enum class ChatsFiltersHighlight {
	Underline = 0,
	Fill = 1,
	Outline = 2,
	Dot = 3,
	MaterialPrimary = 4,
};

inline constexpr auto kChatsFiltersHighlights = std::array{
	ChatsFiltersHighlight::Underline,
	ChatsFiltersHighlight::Fill,
	ChatsFiltersHighlight::Outline,
	ChatsFiltersHighlight::Dot,
	ChatsFiltersHighlight::MaterialPrimary,
};
inline const auto kChatsFiltersHighlightKey = QStringLiteral("folders.highlight");

[[nodiscard]] QString ChatsFiltersHighlightLabel(ChatsFiltersHighlight style);

class ChatsFiltersTabs final : public Ui::SettingsSlider {
public:
	ChatsFiltersTabs(
		not_null<Ui::RpWidget*> parent,
		const style::SettingsSlider &st);

	bool setSectionsAndCheckChanged(
		std::vector<TextWithEntities> &&sections,
		const Text::MarkedContext &context,
		Fn<bool()> paused);

	void fitWidthToSections() override;
	void setUnreadCount(int index, int unreadCount, bool muted);
	void setTabsMode(ChatsFiltersTabsMode mode);
	struct SectionIcon {
		const style::internal::Icon *fallback = nullptr;
		FilterEmojiIconPaint paintEmoji;
	};
	void setSectionIcons(std::vector<SectionIcon> icons);
	void setLockedFrom(int index);
	[[nodiscard]] int lockedFrom() const {
		return _lockedFrom;
	}

	[[nodiscard]] rpl::producer<int> contextMenuRequested() const;
	[[nodiscard]] rpl::producer<> lockedClicked() const;

	void setHorizontalShift(int index, int shift);
	void setRaised(int index);
	[[nodiscard]] int count() const;
	void reorderSections(int oldIndex, int newIndex);
	[[nodiscard]] not_null<DiscreteSlider::Section*> widgetAt(int i) const;
	void setReordering(int value);
	[[nodiscard]] int reordering() const;

	void stopAnimation();

protected:
	struct ShiftedSection {
		not_null<Ui::DiscreteSlider::Section*> section;
		int horizontalShift = 0;
		bool raise = false;
	};
	friend class ChatsFiltersTabsReorder;

	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void contextMenuEvent(QContextMenuEvent *e) override;
	QImage prepareRippleMask(int sectionIndex, const Section &section) override;

	std::vector<ShiftedSection> _sections;

private:
	[[nodiscard]] QImage cacheUnreadCount(int count, bool muted) const;
	[[nodiscard]] int calculateLockedFromX() const;
	[[nodiscard]] auto sectionIcon(int index) const
	-> const style::internal::Icon*;
	[[nodiscard]] int iconExtraWidth(const style::internal::Icon *icon) const;
	[[nodiscard]] int badgeExtraWidth(int index) const;
	void updateSectionsContentWidths();

	using Index = int;
	struct Unread final {
		QImage cache;
		ushort count = 0;
		bool muted = false;
	};
	base::flat_map<Index, Unread> _unreadCounts;
	const style::SettingsSlider &_st;
	const UnreadBadgeStyle _unreadSt;
	const QString _unreadMaxString;
	const int _unreadSkip;
	const int _iconSkip;
	ChatsFiltersTabsMode _tabsMode = ChatsFiltersTabsMode::TextOnly;
<<<<<<< HEAD
	ChatsFiltersHighlight _highlight = ChatsFiltersHighlight::Underline;
	std::vector<const style::internal::Icon*> _sectionIcons;
||||||| 60af640e2f0c7633a0a09c40597081944d04e92f
	std::vector<const style::internal::Icon*> _sectionIcons;
=======
	std::vector<SectionIcon> _sectionIcons;
>>>>>>> 66bf9c30530435d94940a6d87860fb3fe4084e76
	std::vector<int> _cachedBadgeWidths;
	int _cachedBadgeHeight = 0;
	int _lockedFrom = 0;
	int _lockedFromX = 0;
	bool _lockedPressed = false;
	std::optional<Ui::RoundRect> _bar;
	std::optional<Ui::RoundRect> _barActive;
	std::optional<QImage> _lockCache;
	Fn<bool()> _emojiPaused;

	int _reordering = 0;

	rpl::lifetime _paletteLifetime;
	rpl::event_stream<int> _contextMenuRequested;
	rpl::event_stream<> _lockedClicked;

};

} // namespace Ui
