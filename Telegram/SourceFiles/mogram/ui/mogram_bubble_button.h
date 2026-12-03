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

// Кнопка вместо поля ввода (вступить, включить звук, скрыть закреп):
// скруглённый баббл, фон рисуется со скруглением, углы прозрачные.
[[nodiscard]] std::unique_ptr<Ui::FlatButton> Make(
	QWidget *parent,
	const QString &text,
	const style::FlatButton &st);

} // namespace Mogram::BubbleButton
