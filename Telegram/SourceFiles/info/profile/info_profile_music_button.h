/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

<<<<<<< HEAD
#include "ui/widgets/buttons.h"
#include <rpl/event_stream.h>
||||||| 60af640e2f0c7633a0a09c40597081944d04e92f
#include "ui/widgets/buttons.h"
=======
>>>>>>> 66bf9c30530435d94940a6d87860fb3fe4084e76
#include "ui/text/format_song_name.h"
#include "ui/text/text.h"
#include "ui/abstract_button.h"

namespace Info::Profile {

<<<<<<< HEAD
class MusicButton;

// Mogram: плашка музыки внутри заданного виджета (если показана).
[[nodiscard]] MusicButton *FindMusicButton(not_null<QWidget*> inside);

// Mogram: музыка прилегает к шапке, пока показана хотя бы одна плашка.
[[nodiscard]] bool MusicShown();
// Плашка стоит прямо под нижним краем шапки (не прокручена в сторону).
[[nodiscard]] bool MusicAttachedTo(not_null<QWidget*> bar);
[[nodiscard]] std::optional<QColor> MusicBandColor();
[[nodiscard]] rpl::producer<> MusicShownChanges();
// Насколько развёрнута шапка профиля (1 развёрнута, 0 свёрнута). Плашка
// музыки плавно исчезает вместе со сворачиванием шапки.
void SetMusicFade(float64 value);
[[nodiscard]] float64 MusicFade();
[[nodiscard]] rpl::producer<> MusicFadeChanges();
// Плашка музыки стоит отдельной таблеткой под шапкой, а не вдвинута под её
// скруглённые края (свёрнутая шапка, шапка с цветным градиентом).
void SetMusicDetached(bool value);
[[nodiscard]] bool MusicDetached();
||||||| 60af640e2f0c7633a0a09c40597081944d04e92f
=======
struct PillColors {
	QColor fill;
	QColor primary;
	QColor secondary;
};

[[nodiscard]] PillColors ComputePillColors(std::optional<QColor> edge);
void PaintPillBackground(
	QPainter &p,
	const QRect &rect,
	const PillColors &colors);
[[nodiscard]] int PillTextBaseline();
[[nodiscard]] int PillArrowTop();
>>>>>>> 66bf9c30530435d94940a6d87860fb3fe4084e76

struct MusicButtonData {
	Ui::Text::FormatSongName name;
};

class MusicButton final : public Ui::AbstractButton {
public:
	explicit MusicButton(QWidget *parent);
	~MusicButton();

	void updateData(MusicButtonData data);
	void setOverrideBg(std::optional<QColor> color);
	void setOpacity(float64 opacity);
	[[nodiscard]] bool actionable() const;

	// Рисует плашку в произвольном painter (для липкой копии под шапкой).
	void paintContent(QPainter &p);
	// Плашку закрыла липкая копия: сама она не рисуется.
	void setCovered(bool covered);

private:
	void paintEvent(QPaintEvent *e) override;
	void setCounted(bool counted);
	void showEvent(QShowEvent *e) override;
	void visibleTopBottomUpdated(int visibleTop, int visibleBottom) override;
	void hideEvent(QHideEvent *e) override;
	int resizeGetHeight(int newWidth) override;

	[[nodiscard]] int chromeWidth() const;
	void refreshShares(int newWidth);
	void validateCache();
	void paintRun(
		QPainter &p,
		const Ui::Text::String &text,
		int left,
		int share,
		const QColor &color) const;

	Ui::Text::String _performer;
	Ui::Text::String _title;
	std::optional<QColor> _overrideBg;
<<<<<<< HEAD
	int _lastVisibleTop = -1000;
	int _visibleTop = 0;
||||||| 60af640e2f0c7633a0a09c40597081944d04e92f
=======
	PillColors _colors;
	QImage _cache;
>>>>>>> 66bf9c30530435d94940a6d87860fb3fe4084e76

	const QString _noteSymbol;
	float64 _opacity = 0.;
	const int _noteWidth;
<<<<<<< HEAD
	bool _counted = false;
	bool _covered = false;

};

// Mogram: копия плашки, прилипшая под свёрнутой шапкой профиля: содержимое
// уезжает под неё при прокрутке, а не обрезается по краю шапки.
class MusicSticky final : public Ui::RpWidget {
public:
	explicit MusicSticky(QWidget *parent);
	~MusicSticky();

	void setButton(MusicButton *button);

private:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;

	QPointer<MusicButton> _button;
	bool _pressed = false;
||||||| 60af640e2f0c7633a0a09c40597081944d04e92f
=======
	const int _baseline;
	const int _arrowTop;
	int _textSkip = 0;
	int _performerShare = 0;
	int _titleShare = 0;
>>>>>>> 66bf9c30530435d94940a6d87860fb3fe4084e76

};

} // namespace Info::Profile
