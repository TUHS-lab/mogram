// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
#include "mogram/ui/mogram_bubble_button.h"

#include "ui/effects/ripple_animation.h"
#include "ui/widgets/buttons.h"
#include "ui/painter.h"
#include "styles/style_widgets.h"

namespace Mogram::BubbleButton {
int Radius(int height);
const style::FlatButton &TransparentStyle(const style::FlatButton &st);
void PaintBackground(
	QPainter &p,
	QRect rect,
	const style::FlatButton &st,
	bool over);

namespace {

class Button final : public Ui::FlatButton {
public:
	Button(QWidget *parent, const QString &text, const style::FlatButton &st)
	: FlatButton(parent, text, TransparentStyle(st))
	, _bg(st) {
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		{
			auto p = QPainter(this);
			PaintBackground(p, rect(), _bg, isOver());
		}
		FlatButton::paintEvent(e);
	}

	QImage prepareRippleMask() const override {
		return Ui::RippleAnimation::RoundRectMask(size(), Radius(height()));
	}

private:
	const style::FlatButton &_bg;

};

} // namespace

int Skip() {
	return style::ConvertScale(10);
}

int Radius(int height) {
	return std::min(style::ConvertScale(22), height / 2);
}

const style::FlatButton &TransparentStyle(
		const style::FlatButton &st) {
	static auto cache = base::flat_map<
		const style::FlatButton*,
		std::unique_ptr<style::FlatButton>>();
	auto &result = cache[&st];
	if (!result) {
		result = std::make_unique<style::FlatButton>(st);
		result->bgColor = st::transparent;
		result->overBgColor = st::transparent;
	}
	return *result;
}

void PaintBackground(
		QPainter &p,
		QRect rect,
		const style::FlatButton &st,
		bool over) {
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(over ? st.overBgColor : st.bgColor);
	const auto radius = Radius(rect.height());
	p.drawRoundedRect(rect, radius, radius);
}

std::unique_ptr<Ui::FlatButton> Make(
		QWidget *parent,
		const QString &text,
		const style::FlatButton &st) {
	return std::make_unique<Button>(parent, text, st);
}

void PaintAvatarRowHighlight(
		QPainter &p,
		QRect row,
		const QBrush &brush,
		int photoLeft,
		int photoSize) {
	const auto skip = style::ConvertScale(2);
	const auto height = std::max(row.height() - 2 * skip, photoSize);
	const auto radius = height / 2.;
	const auto center = photoLeft + photoSize / 2.;
	const auto side = std::max(center - radius, 0.);
	const auto top = row.y() + (row.height() - height) / 2.;
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(brush);
	p.drawRoundedRect(
		QRectF(row.x() + side, top, row.width() - 2 * side, height),
		radius,
		radius);
	p.restore();
}

} // namespace Mogram::BubbleButton
