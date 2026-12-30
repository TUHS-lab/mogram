// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
#pragma once

namespace style {
struct FlatButton;
} // namespace style

namespace Ui {
class FlatButton;
} // namespace Ui

namespace Mogram::BubbleButton {

// Отступ баббла от краёв окна, как у панели ввода.
[[nodiscard]] int Skip();
[[nodiscard]] int Radius(int height);

// Тот же стиль без своей заливки: фон баббла рисует PaintBackground.
[[nodiscard]] const style::FlatButton &TransparentStyle(
	const style::FlatButton &st);
void PaintBackground(
	QPainter &p,
	QRect rect,
	const style::FlatButton &st,
	bool over);

// Кнопка вместо поля ввода (вступить, включить звук, скрыть закреп):
// скруглённый баббл, фон рисуется со скруглением, углы прозрачные.
[[nodiscard]] std::unique_ptr<Ui::FlatButton> Make(
	QWidget *parent,
	const QString &text,
	const style::FlatButton &st);

// Подсветка строки меню с круглой аватаркой: полукруглый край
// концентричен аватарке, поэтому круг никогда не выходит за подсветку.
void PaintAvatarRowHighlight(
	QPainter &p,
	QRect row,
	const QBrush &brush,
	int photoLeft,
	int photoSize);

} // namespace Mogram::BubbleButton
