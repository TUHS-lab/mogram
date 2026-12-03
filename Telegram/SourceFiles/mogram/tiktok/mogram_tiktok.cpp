// This file is part of Mogram. See LEGAL for license information.
#include "mogram/tiktok/mogram_tiktok.h"

#include "lang/lang_keys.h"
#include "mogram/lang/mogram_lang.h"
#include "mogram/settings/mogram_settings.h"
#include "styles/style_info.h"
#include "styles/style_widgets.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "webview/webview_embed.h"
#include "webview/webview_interface.h"
#include "window/section_memento.h"
#include "window/section_widget.h"

#include <QContextMenuEvent>
#include <QSvgRenderer>
#include <QTemporaryDir>
#include <QUrl>

#include <array>

namespace Mogram::TikTok {
namespace {

constexpr auto kWidthProperty = "mogTikTokWidth";

// The desktop feed has a minimum width for navigation, video and actions.
constexpr auto kFitPage = R"JS(
(() => {
	if (window.top !== window) return;
	let frame = 0;
	let applied = 0;
	const fit = () => {
		frame = 0;
		const zoom = Math.min(1, window.innerWidth / 640);
		if (!zoom || zoom === applied) return;
		applied = zoom;
		const root = document.documentElement;
		root.style.setProperty('zoom', String(zoom), 'important');
		root.style.setProperty('overflow-x', 'hidden', 'important');
	};
	const schedule = () => {
		if (!frame) frame = requestAnimationFrame(fit);
	};
	window.addEventListener('resize', schedule, { passive: true });
	document.addEventListener('DOMContentLoaded', schedule, { once: true });
	schedule();
})();
)JS";

// Brand marks from Simple Icons (CC0).
constexpr auto kTikTokLogo =
	"M12.525.02c1.31-.02 2.61-.01 3.91-.02.08 1.53.63 3.09 1.75 4.17"
	" 1.12 1.11 2.7 1.62 4.24 1.79v4.03c-1.44-.05-2.89-.35-4.2-.97"
	"-.57-.26-1.1-.59-1.62-.93-.01 2.92.01 5.84-.02 8.75-.08 1.4-.54"
	" 2.79-1.35 3.94-1.31 1.92-3.58 3.17-5.91 3.21-1.43.08-2.86-.31"
	"-4.08-1.03-2.02-1.19-3.44-3.37-3.65-5.71-.02-.5-.03-1-.01-1.49"
	".18-1.9 1.12-3.72 2.58-4.96 1.66-1.44 3.98-2.13 6.15-1.72"
	".02 1.48-.04 2.96-.04 4.44-.99-.32-2.15-.23-3.02.37-.63.41"
	"-1.11 1.04-1.36 1.75-.21.51-.15 1.07-.14 1.61.24 1.64 1.82"
	" 3.02 3.5 2.87 1.12-.01 2.19-.66 2.77-1.61.19-.33.4-.67"
	".41-1.06.1-1.79.06-3.57.07-5.36.01-4.03-.01-8.05.02-12.07z";

constexpr auto kTwitterLogo =
	"M14.234 10.162 22.977 0h-2.072l-7.591 8.824L7.251 0H.258"
	"l9.168 13.343L.258 24H2.33l8.016-9.318L16.749 24h6.993z"
	"m-2.837 3.299-.929-1.329L3.076 1.56h3.182l5.965 8.532"
	".929 1.329 7.754 11.09h-3.182z";

constexpr auto kShortsLogo =
	"m18.931 9.99-1.441-.601 1.717-.913a4.48 4.48 0 0 0 1.874-6.078"
	" 4.506 4.506 0 0 0-6.09-1.874L4.792 5.929a4.504 4.504 0 0 0"
	"-2.402 4.193 4.521 4.521 0 0 0 2.666 3.904c.036.012 1.442.6"
	" 1.442.6l-1.706.901a4.51 4.51 0 0 0-2.369 3.967A4.528 4.528"
	" 0 0 0 6.93 24c.725 0 1.437-.174 2.08-.508l10.21-5.406a4.494"
	" 4.494 0 0 0 2.39-4.192 4.525 4.525 0 0 0-2.678-3.904Z"
	"M9.597 15.19V8.824l6.007 3.184z";

struct Service {
	const char *title;
	const char *url;
	const char *logo;
	QStringView domain;
	QStringView alternateDomain;
};

constexpr auto kServices = std::array{
	Service{
		"TikTok",
		"https://www.tiktok.com/",
		kTikTokLogo,
		u"tiktok.com",
		{},
	},
	Service{
		"Twitter (X)",
		"https://x.com/",
		kTwitterLogo,
		u"x.com",
		u"twitter.com",
	},
	Service{
		"YouTube Shorts",
		"https://www.youtube.com/shorts",
		kShortsLogo,
		u"youtube.com",
		{},
	},
};

[[nodiscard]] const QString &ServiceKey() {
	static const auto result = [] {
		const auto key = u"social.service"_q;
		Settings::Register({
			.key = key,
			.title = key,
			.kind = Settings::Kind::Int,
			.defaultValue = 0,
			.minValue = 0,
			.maxValue = int(kServices.size()) - 1,
			.hidden = true,
		});
		return key;
	}();
	return result;
}

[[nodiscard]] QString ServiceTitle(const Service &service) {
	return QString::fromUtf8(Lang::Tr(service.title));
}

[[nodiscard]] bool AllowsNavigation(
		const Service &service,
		const QUrl &url,
		bool popup) {
	if (popup || !url.isValid() || url.scheme() != u"https"_q) {
		return false;
	}
	const auto host = url.host();
	const auto matches = [&](QStringView domain) {
		return !domain.isEmpty() && (host == domain
			|| (host.size() > domain.size()
				&& host.endsWith(domain)
				&& host[host.size() - domain.size() - 1] == u'.'));
	};
	return matches(service.domain) || matches(service.alternateDomain);
}

class Button final : public Ui::IconButton {
public:
	explicit Button(QWidget *parent)
	: IconButton(parent, st::topBarSearch) {
		setFocusPolicy(Qt::TabFocus);
		Settings::IntValue(ServiceKey()) | rpl::on_next([=](int index) {
			_index = index;
			const auto title = ServiceTitle(kServices[_index]);
			const auto hint = QString::fromUtf8(Lang::Tr(
				"Нажмите правой кнопкой, чтобы сменить сервис"));
			setAccessibleName(title);
			setAccessibleDescription(hint);
			setToolTip(title + u'\n' + hint);
			update();
		}, lifetime());
	}

protected:
	void contextMenuEvent(QContextMenuEvent *e) override {
		const auto menu = new Ui::PopupMenu(this);
		for (auto i = 0; i != int(kServices.size()); ++i) {
			menu->addAction(ServiceTitle(kServices[i]), [=] {
				Settings::SetInt(ServiceKey(), i);
			})->setEnabled(i != _index);
		}
		menu->popup(e->reason() == QContextMenuEvent::Keyboard
			? mapToGlobal(rect().bottomLeft())
			: e->globalPos());
		e->accept();
	}

	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		paintRipple(p, st().rippleAreaPosition);
		const auto color = (isOver() || hasFocus())
			? st::menuIconFgOver
			: st::menuIconFg;
		const auto size = style::ConvertScale(18);
		const auto svg = QByteArray("<svg xmlns='http://www.w3.org/2000/svg'"
			" viewBox='0 0 24 24'><path fill='")
			+ color->c.name().toLatin1()
			+ "' d='" + kServices[_index].logo + "'/></svg>";
		auto renderer = QSvgRenderer(svg);
		renderer.render(&p, QRectF(
			(width() - size) / 2.,
			(height() - size) / 2.,
			size,
			size));
	}

private:
	int _index = 0;
};

class Section final : public Window::SectionWidget {
public:
	Section(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		const Service &service);
	~Section() override;

	bool showInternal(
			not_null<Window::SectionMemento*>,
			const Window::SectionShow &) override {
		return false;
	}

	QRect floatPlayerAvailableRect() override {
		return QRect(mapToGlobal(QPoint()), size());
	}

	bool floatPlayerHandleWheelEvent(QEvent *) override {
		return false;
	}

	rpl::producer<> removeRequests() const override {
		return _close->clicks() | rpl::to_empty;
	}

protected:
	void resizeEvent(QResizeEvent *) override;
	void showFinishedHook() override;
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;
	void paintEvent(QPaintEvent *event) override {
		QPainter(this).fillRect(event->rect(), st::windowBg);
	}

private:
	Ui::FlatLabel *_title = nullptr;
	Ui::IconButton *_close = nullptr;
	Ui::FlatLabel *_error = nullptr;
	bool _failed = true;
	bool _loaded = false;
	QTemporaryDir _storage;
	std::string _storageToken = Webview::GenerateStorageToken();
	std::unique_ptr<Webview::Window> _webview;
};

Section::Section(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	const Service &service)
: SectionWidget(parent, controller)
, _title(Ui::CreateChild<Ui::FlatLabel>(
	this, ServiceTitle(service), st::infoTopBarTitle))
, _close(Ui::CreateChild<Ui::IconButton>(this, st::infoTopBarClose))
, _error(Ui::CreateChild<Ui::FlatLabel>(
	this, tr::lng_bot_webview_failed(tr::now), st::defaultFlatLabel)) {
	_close->setAccessibleName(tr::lng_close(tr::now));
	if (!_storage.isValid()) {
		return;
	}
	_webview = std::make_unique<Webview::Window>(this, Webview::WindowConfig{
		.opaqueBg = st::windowBg->c,
		.storageId = { _storage.path(), QByteArray::fromStdString(_storageToken) },
		.safe = true,
	});
	if (_webview->widget()) {
		_failed = false;
		_error->hide();
		_webview->setNavigationPolicyHandler([service](
				QString address,
				bool popup) {
			return AllowsNavigation(service, QUrl(address), popup);
		});
		_webview->setNavigationDoneHandler([=](bool success) {
			if (!_loaded) {
				_loaded = success;
				_failed = !success;
				showFinishedHook();
			}
		});
		if (service.domain == u"tiktok.com") {
			_webview->init(QByteArray(kFitPage));
		}
		_webview->navigate(QString::fromLatin1(service.url));
	}
}

Section::~Section() {
	_webview.reset();
	Webview::ClearStorageDataByToken(_storageToken);
	if (_storage.isValid()
		&& Webview::DeferTemporaryStorageRemoval(_storage.path())) {
		_storage.setAutoRemove(false);
	}
}

void Section::showFinishedHook() {
	_error->setVisible(_failed);
	if (const auto view = _webview ? _webview->widget() : nullptr) {
		const auto visible = isVisible() && !_failed;
		view->setVisible(visible);
		_webview->setVisible(visible);
	}
}

void Section::showEvent(QShowEvent *event) {
	SectionWidget::showEvent(event);
	showFinishedHook();
}

void Section::hideEvent(QHideEvent *event) {
	if (_webview && _webview->valid()) {
		_webview->setVisible(false);
	}
	SectionWidget::hideEvent(event);
}

void Section::resizeEvent(QResizeEvent *) {
	const auto header = _close->height();
	_close->moveToRight(0, 0);
	_title->moveToLeft(
		style::ConvertScale(16), (header - _title->height()) / 2);
	_error->resizeToWidth(std::max(1, width() - style::ConvertScale(32)));
	_error->moveToLeft(
		style::ConvertScale(16), header + style::ConvertScale(12));
	if (const auto view = _webview ? _webview->widget() : nullptr) {
		const auto gutter = style::ConvertScale(10);
		view->setGeometry(
			style::RightToLeft() ? 0 : gutter,
			header,
			std::max(0, width() - gutter),
			std::max(0, height() - header));
	}
}

class Memento final : public Window::SectionMemento {
public:
	bool instant() const override {
		return true;
	}

	object_ptr<Window::SectionWidget> createWidget(
			QWidget *parent,
			not_null<Window::SessionController*> controller,
			Window::Column column,
			const QRect &geometry) override {
		if (column != Window::Column::Third) {
			return nullptr;
		}
		const auto &service = kServices[Settings::Int(ServiceKey())];
		auto result = object_ptr<Section>(parent, controller, service);
		result->setGeometry(geometry);
		return result;
	}
};

} // namespace

int ColumnWidth(const QWidget &window) {
	const auto stored = window.property(kWidthProperty);
	return stored.isValid() ? stored.toInt() : style::ConvertScale(480);
}

void SetColumnWidth(QWidget &window, int width) {
	window.setProperty(kWidthProperty, std::clamp(
		width, style::ConvertScale(320), style::ConvertScale(760)));
}

Ui::IconButton *MakeButton(QWidget *parent) {
	return Ui::CreateChild<Button>(parent);
}

rpl::producer<> ServiceChanges() {
	return Settings::IntValue(ServiceKey()) | rpl::skip(1) | rpl::to_empty;
}

std::shared_ptr<Window::SectionMemento> MakeSection() {
	return std::make_shared<Memento>();
}

bool IsSection(not_null<Window::SectionMemento*> memento) {
	return dynamic_cast<Memento*>(memento.get()) != nullptr;
}

} // namespace Mogram::TikTok
