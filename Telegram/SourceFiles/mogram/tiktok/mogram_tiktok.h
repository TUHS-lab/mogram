// This file is part of Mogram. See LEGAL for license information.
#pragma once

namespace Ui {
class IconButton;
} // namespace Ui

namespace Window {
class SectionMemento;
} // namespace Window

namespace Mogram::TikTok {

[[nodiscard]] int ColumnWidth(const QWidget &window);
void SetColumnWidth(QWidget &window, int width);

[[nodiscard]] Ui::IconButton *MakeButton(QWidget *parent);
[[nodiscard]] rpl::producer<> ServiceChanges();
[[nodiscard]] std::shared_ptr<Window::SectionMemento> MakeSection();
[[nodiscard]] bool IsSection(not_null<Window::SectionMemento*> memento);

} // namespace Mogram::TikTok
