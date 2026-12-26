#pragma once

#include "ui/rp_widget.h"
#include "ui/painter.h"
#include "webview/webview_interface.h"
#include "styles/palette.h"

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QTime>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtCore/QUrlQuery>
#include <QtGui/QClipboard>
#include <QtGui/QFont>
#include <QtGui/QFontDatabase>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPixmap>
#include <QtGui/QSyntaxHighlighter>
#include <QtGui/QTextBlock>
#include <QtGui/QTextCharFormat>
#include <QtGui/QTextCursor>
#include <QtGui/QTextDocument>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QStyle>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <map>
#include <vector>

namespace Ui::BotWebView {

enum class DevHighlightMode {
	Plain,
	Json,
	Code,
	Html,
	Headers,
	Console,
};

class CodeSyntaxHighlighter final : public QSyntaxHighlighter {
public:
	explicit CodeSyntaxHighlighter(QTextDocument *doc)
	: QSyntaxHighlighter(doc)
	, _reJsonKey(u"\"(?:\\\\.|[^\"\\\\])*\"(?=\\s*:)"_q)
	, _reString(u"\"(?:\\\\.|[^\"\\\\])*\"|'(?:\\\\.|[^'\\\\])*'|`(?:\\\\.|[^`\\\\])*`"_q)
	, _reNumber(u"\\b-?(?:0x[0-9a-fA-F]+|\\d+(?:\\.\\d+)?(?:[eE][+-]?\\d+)?)\\b"_q)
	, _reJsonBool(u"\\b(?:true|false|null)\\b"_q)
	, _reKeyword(u"\\b(?:const|let|var|function|return|if|else|for|while|do|switch|case|break|continue|class|extends|new|try|catch|finally|throw|async|await|import|export|from|default|typeof|instanceof|in|of|this|super|true|false|null|undefined|void|delete|yield|static|get|set|display|color|background|border|margin|padding|position|flex|grid|width|height|font|important)\\b"_q)
	, _reLineComment(u"//[^\\n]*"_q)
	, _reHtmlTag(u"</?[A-Za-z][A-Za-z0-9:-]*|/?>"_q)
	, _reHtmlAttr(u"\\b[A-Za-z_:][A-Za-z0-9_.:-]*(?=\\s*=)"_q)
	, _reHtmlComment(u"<!--.*?-->"_q)
	, _reSection(u"^===.*===$"_q)
	, _reHeaderKey(u"^([A-Za-zА-Яа-я0-9_.-]+)(\\s*[:=])"_q)
	, _reConsoleTime(u"^\\[\\d{2}:\\d{2}:\\d{2}\\.\\d{3}\\]"_q)
	, _reConsoleErr(u"\\[ERR\\].*$"_q)
	, _reConsoleWrn(u"\\[WRN\\].*$"_q)
	, _reConsoleIn(u"\\[JS>\\].*$"_q)
	, _reConsoleRes(u"\\[ <=\\].*$"_q) {
		updatePalette(true);
	}

	void setMode(DevHighlightMode mode) {
		if (_mode == mode) {
			return;
		}
		_mode = mode;
		rehighlight();
	}

	void updatePalette(bool dark) {
		_dark = dark;
		_fmtKey.setForeground(dark ? QColor(0x7d, 0xd3, 0xfc) : QColor(0x03, 0x69, 0xa1));
		_fmtString.setForeground(dark ? QColor(0x86, 0xef, 0xac) : QColor(0x15, 0x80, 0x3d));
		_fmtNumber.setForeground(dark ? QColor(0xfc, 0xd3, 0x4d) : QColor(0xb4, 0x53, 0x09));
		_fmtKeyword.setForeground(dark ? QColor(0xc4, 0xb5, 0xfd) : QColor(0x7e, 0x22, 0xce));
		_fmtKeyword.setFontWeight(QFont::DemiBold);
		_fmtComment.setForeground(dark ? QColor(0x64, 0x74, 0x8b) : QColor(0x94, 0xa3, 0xb8));
		_fmtComment.setFontItalic(true);
		_fmtTag.setForeground(dark ? QColor(0xf8, 0x71, 0x71) : QColor(0xb9, 0x1c, 0x1c));
		_fmtAttr.setForeground(dark ? QColor(0xfb, 0xbf, 0x24) : QColor(0xb4, 0x53, 0x09));
		_fmtSection.setForeground(dark ? QColor(0x60, 0xa5, 0xfa) : QColor(0x25, 0x63, 0xeb));
		_fmtSection.setFontWeight(QFont::Bold);
		_fmtMuted.setForeground(dark ? QColor(0x6b, 0x72, 0x80) : QColor(0x94, 0xa3, 0xb8));
		_fmtErr.setForeground(dark ? QColor(0xf8, 0x71, 0x71) : QColor(0xdc, 0x26, 0x26));
		_fmtWrn.setForeground(dark ? QColor(0xfb, 0xbf, 0x24) : QColor(0xd9, 0x77, 0x06));
		_fmtIn.setForeground(dark ? QColor(0x38, 0xbd, 0xf8) : QColor(0x02, 0x84, 0xc7));
		_fmtRes.setForeground(dark ? QColor(0x4a, 0xde, 0x80) : QColor(0x16, 0xa3, 0x4a));
		rehighlight();
	}

protected:
	void highlightBlock(const QString &text) override {
		if (_mode == DevHighlightMode::Plain || text.isEmpty() || text.size() > 12000) {
			return;
		}
		const auto apply = [&](const QRegularExpression &re, const QTextCharFormat &fmt, int group = 0) {
			auto it = re.globalMatch(text);
			while (it.hasNext()) {
				const auto m = it.next();
				setFormat(m.capturedStart(group), m.capturedLength(group), fmt);
			}
		};
		switch (_mode) {
		case DevHighlightMode::Json:
			apply(_reNumber, _fmtNumber);
			apply(_reJsonBool, _fmtKeyword);
			apply(_reString, _fmtString);
			apply(_reJsonKey, _fmtKey);
			break;
		case DevHighlightMode::Code:
			apply(_reKeyword, _fmtKeyword);
			apply(_reNumber, _fmtNumber);
			apply(_reString, _fmtString);
			apply(_reLineComment, _fmtComment);
			break;
		case DevHighlightMode::Html:
			apply(_reHtmlTag, _fmtTag);
			apply(_reHtmlAttr, _fmtAttr);
			apply(_reString, _fmtString);
			apply(_reHtmlComment, _fmtComment);
			break;
		case DevHighlightMode::Headers:
			if (_reSection.match(text).hasMatch()) {
				setFormat(0, text.size(), _fmtSection);
			} else {
				const auto m = _reHeaderKey.match(text);
				if (m.hasMatch()) {
					setFormat(m.capturedStart(1), m.capturedLength(1), _fmtKey);
					setFormat(m.capturedStart(2), m.capturedLength(2), _fmtMuted);
				} else {
					apply(_reJsonKey, _fmtKey);
					apply(_reNumber, _fmtNumber);
					apply(_reJsonBool, _fmtKeyword);
				}
			}
			break;
		case DevHighlightMode::Console:
			apply(_reConsoleErr, _fmtErr);
			apply(_reConsoleWrn, _fmtWrn);
			apply(_reConsoleIn, _fmtIn);
			apply(_reConsoleRes, _fmtRes);
			apply(_reConsoleTime, _fmtMuted);
			break;
		case DevHighlightMode::Plain:
			break;
		}
	}

private:
	DevHighlightMode _mode = DevHighlightMode::Plain;
	bool _dark = true;
	QRegularExpression _reJsonKey;
	QRegularExpression _reString;
	QRegularExpression _reNumber;
	QRegularExpression _reJsonBool;
	QRegularExpression _reKeyword;
	QRegularExpression _reLineComment;
	QRegularExpression _reHtmlTag;
	QRegularExpression _reHtmlAttr;
	QRegularExpression _reHtmlComment;
	QRegularExpression _reSection;
	QRegularExpression _reHeaderKey;
	QRegularExpression _reConsoleTime;
	QRegularExpression _reConsoleErr;
	QRegularExpression _reConsoleWrn;
	QRegularExpression _reConsoleIn;
	QRegularExpression _reConsoleRes;
	QTextCharFormat _fmtKey;
	QTextCharFormat _fmtString;
	QTextCharFormat _fmtNumber;
	QTextCharFormat _fmtKeyword;
	QTextCharFormat _fmtComment;
	QTextCharFormat _fmtTag;
	QTextCharFormat _fmtAttr;
	QTextCharFormat _fmtSection;
	QTextCharFormat _fmtMuted;
	QTextCharFormat _fmtErr;
	QTextCharFormat _fmtWrn;
	QTextCharFormat _fmtIn;
	QTextCharFormat _fmtRes;
};

class CodeEditor final : public QPlainTextEdit {
public:
	explicit CodeEditor(QWidget *parent, bool showLineNumbers = true)
	: QPlainTextEdit(parent)
	, _showLineNumbers(showLineNumbers) {
		setReadOnly(true);
		setFrameShape(QFrame::NoFrame);
		setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 2);
		_highlighter = new CodeSyntaxHighlighter(document());
		if (_showLineNumbers) {
			_gutter = new GutterWidget(this);
			QObject::connect(this, &QPlainTextEdit::blockCountChanged, [this](int) {
				updateGutterWidth();
			});
			QObject::connect(this, &QPlainTextEdit::updateRequest, [this](const QRect &rect, int dy) {
				if (!_gutter) {
					return;
				}
				if (dy) {
					_gutter->scroll(0, dy);
				} else {
					_gutter->update(0, rect.y(), _gutter->width(), rect.height());
				}
				if (rect.contains(viewport()->rect())) {
					updateGutterWidth();
				}
			});
			updateGutterWidth();
		}
		QObject::connect(this, &QPlainTextEdit::cursorPositionChanged, [this] {
			refreshExtraSelections();
		});
		updateThemeColors(true, QColor(0x11, 0x13, 0x18), QColor(0x3b, 0x82, 0xf6));
	}

	void setHighlightMode(DevHighlightMode mode) {
		if (_highlighter) {
			_highlighter->setMode(mode);
		}
	}

	void updateThemeColors(bool dark, QColor editorBg, QColor accent) {
		_dark = dark;
		_gutterBg = dark ? editorBg.lighter(112) : editorBg.darker(103);
		_gutterFg = dark ? QColor(0x64, 0x74, 0x8b) : QColor(0x94, 0xa3, 0xb8);
		_gutterActiveFg = dark ? QColor(0xcb, 0xd5, 0xe1) : QColor(0x33, 0x41, 0x55);
		_gutterBorder = dark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 16);
		_lineHighlightBg = dark ? QColor(255, 255, 255, 10) : QColor(15, 23, 42, 10);
		_matchBg = dark ? QColor(0xf5, 0x9e, 0x0b, 64) : QColor(0xfb, 0xbf, 0x24, 96);
		_activeMatchBg = QColor(accent.red(), accent.green(), accent.blue(), dark ? 140 : 120);
		if (_highlighter) {
			_highlighter->updatePalette(dark);
		}
		if (_gutter) {
			_gutter->update();
		}
		refreshExtraSelections();
	}

	void setContentText(const QString &text, DevHighlightMode mode) {
		if (_highlighter) {
			_highlighter->setMode(DevHighlightMode::Plain);
		}
		setPlainText(text);
		if (_highlighter) {
			_highlighter->setMode(mode);
		}
		rebuildSearchMatches(false);
		updateGutterWidth();
	}

	[[nodiscard]] std::pair<int, int> setSearchQuery(const QString &query, bool jumpFirst) {
		_searchNeedle = query;
		rebuildSearchMatches(jumpFirst);
		return { _activeMatchIndex + 1, int(_matchPositions.size()) };
	}

	[[nodiscard]] std::pair<int, int> stepSearch(bool backward) {
		if (_searchNeedle.isEmpty()) {
			return { 0, 0 };
		}
		if (_matchPositions.empty()) {
			rebuildSearchMatches(false);
		}
		if (_matchPositions.empty()) {
			return { 0, 0 };
		}
		if (backward) {
			_activeMatchIndex = (_activeMatchIndex <= 0)
				? int(_matchPositions.size()) - 1
				: (_activeMatchIndex - 1);
		} else {
			_activeMatchIndex = (_activeMatchIndex + 1) % int(_matchPositions.size());
		}
		selectMatchAt(_activeMatchIndex);
		return { _activeMatchIndex + 1, int(_matchPositions.size()) };
	}

	[[nodiscard]] int gutterWidth() const {
		if (!_showLineNumbers) {
			return 0;
		}
		auto digits = 2;
		auto maxBlocks = std::max(1, blockCount());
		while (maxBlocks >= 100) {
			maxBlocks /= 10;
			++digits;
		}
		return 16 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
	}

protected:
	void resizeEvent(QResizeEvent *e) override {
		QPlainTextEdit::resizeEvent(e);
		if (_gutter) {
			const auto cr = contentsRect();
			_gutter->setGeometry(QRect(cr.left(), cr.top(), gutterWidth(), cr.height()));
		}
	}

private:
	class GutterWidget final : public QWidget {
	public:
		explicit GutterWidget(CodeEditor *editor)
		: QWidget(editor)
		, _editor(editor) {
		}

		[[nodiscard]] QSize sizeHint() const override {
			return QSize(_editor->gutterWidth(), 0);
		}

	protected:
		void paintEvent(QPaintEvent *e) override {
			_editor->paintGutter(e);
		}

	private:
		CodeEditor *_editor = nullptr;
	};

	void updateGutterWidth() {
		if (_showLineNumbers) {
			setViewportMargins(gutterWidth(), 0, 0, 0);
			if (_gutter) {
				const auto cr = contentsRect();
				_gutter->setGeometry(QRect(cr.left(), cr.top(), gutterWidth(), cr.height()));
			}
		}
	}

	void paintGutter(QPaintEvent *e) {
		if (!_gutter) {
			return;
		}
		auto p = QPainter(_gutter);
		p.fillRect(e->rect(), _gutterBg);
		p.fillRect(_gutter->width() - 1, e->rect().top(), 1, e->rect().height(), _gutterBorder);

		auto block = firstVisibleBlock();
		auto blockNumber = block.blockNumber();
		auto top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
		auto bottom = top + qRound(blockBoundingRect(block).height());
		const auto currentBlock = textCursor().blockNumber();
		auto font = this->font();
		font.setPointSizeF(std::max(8.5, font.pointSizeF() - 1.0));
		p.setFont(font);

		while (block.isValid() && top <= e->rect().bottom()) {
			if (block.isVisible() && bottom >= e->rect().top()) {
				p.setPen(blockNumber == currentBlock ? _gutterActiveFg : _gutterFg);
				p.drawText(
					0,
					top,
					_gutter->width() - 8,
					fontMetrics().height(),
					Qt::AlignRight | Qt::AlignVCenter,
					QString::number(blockNumber + 1));
			}
			block = block.next();
			top = bottom;
			bottom = top + qRound(blockBoundingRect(block).height());
			++blockNumber;
		}
	}

	void rebuildSearchMatches(bool jumpFirst) {
		_matchPositions.clear();
		_activeMatchIndex = -1;
		if (!_searchNeedle.isEmpty()) {
			const auto text = toPlainText();
			auto pos = 0;
			const auto needleLen = _searchNeedle.size();
			while (_matchPositions.size() < 2000) {
				const auto found = text.indexOf(_searchNeedle, pos, Qt::CaseInsensitive);
				if (found < 0) {
					break;
				}
				_matchPositions.push_back(found);
				pos = found + std::max(1, needleLen);
			}
			if (!_matchPositions.empty()) {
				_activeMatchIndex = 0;
				if (jumpFirst) {
					selectMatchAt(0);
					return;
				}
			}
		}
		refreshExtraSelections();
	}

	void selectMatchAt(int index) {
		if (index < 0 || index >= int(_matchPositions.size())) {
			return;
		}
		auto c = textCursor();
		c.setPosition(_matchPositions[index]);
		c.setPosition(_matchPositions[index] + _searchNeedle.size(), QTextCursor::KeepAnchor);
		setTextCursor(c);
		centerCursor();
		refreshExtraSelections();
	}

	void refreshExtraSelections() {
		auto selections = QList<QTextEdit::ExtraSelection>();
		if (_showLineNumbers) {
			auto lineSel = QTextEdit::ExtraSelection();
			lineSel.format.setBackground(_lineHighlightBg);
			lineSel.format.setProperty(QTextFormat::FullWidthSelection, true);
			lineSel.cursor = textCursor();
			lineSel.cursor.clearSelection();
			selections.push_back(lineSel);
		}
		const auto needleLen = _searchNeedle.size();
		const auto limit = std::min(int(_matchPositions.size()), 400);
		for (auto i = 0; i < limit; ++i) {
			auto sel = QTextEdit::ExtraSelection();
			sel.format.setBackground(i == _activeMatchIndex ? _activeMatchBg : _matchBg);
			auto c = textCursor();
			c.setPosition(_matchPositions[i]);
			c.setPosition(_matchPositions[i] + needleLen, QTextCursor::KeepAnchor);
			sel.cursor = c;
			selections.push_back(sel);
		}
		setExtraSelections(selections);
		if (_gutter) {
			_gutter->update();
		}
	}

	bool _showLineNumbers = true;
	bool _dark = true;
	GutterWidget *_gutter = nullptr;
	CodeSyntaxHighlighter *_highlighter = nullptr;
	QColor _gutterBg;
	QColor _gutterFg;
	QColor _gutterActiveFg;
	QColor _gutterBorder;
	QColor _lineHighlightBg;
	QColor _matchBg;
	QColor _activeMatchBg;
	QString _searchNeedle;
	std::vector<int> _matchPositions;
	int _activeMatchIndex = -1;
};

class CheckerImageCanvas final : public QWidget {
public:
	explicit CheckerImageCanvas(QWidget *parent)
	: QWidget(parent) {
		setMinimumSize(180, 180);
	}

	void setImage(const QImage &img, const QString &metaText) {
		_pixmap = QPixmap::fromImage(img);
		_metaText = metaText;
		update();
	}

	void clearImage() {
		_pixmap = QPixmap();
		_metaText.clear();
		update();
	}

	void setDarkTheme(bool dark) {
		_dark = dark;
		update();
	}

protected:
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		const auto bg = _dark ? QColor(0x0d, 0x10, 0x16) : QColor(0xf1, 0xf5, 0xf9);
		p.fillRect(rect(), bg);
		if (_pixmap.isNull()) {
			return;
		}
		const auto margin = 28;
		const auto footerH = 34;
		const auto avail = rect().adjusted(margin, margin, -margin, -(margin + footerH));
		if (avail.width() < 16 || avail.height() < 16) {
			return;
		}
		const auto targetSize = _pixmap.size().scaled(
			std::min(avail.width(), std::max(64, _pixmap.width() * 2)),
			std::min(avail.height(), std::max(64, _pixmap.height() * 2)),
			Qt::KeepAspectRatio);
		const auto imgRect = QRect(
			avail.center().x() - targetSize.width() / 2,
			avail.center().y() - targetSize.height() / 2,
			targetSize.width(),
			targetSize.height());

		const auto frameRect = imgRect.adjusted(-10, -10, 10, 10);
		p.save();
		auto path = QPainterPath();
		path.addRoundedRect(frameRect, 12, 12);
		p.setClipPath(path);
		const auto tile = 10;
		const auto c1 = _dark ? QColor(0x1b, 0x20, 0x2b) : QColor(0xff, 0xff, 0xff);
		const auto c2 = _dark ? QColor(0x14, 0x18, 0x21) : QColor(0xe2, 0xe8, 0xf0);
		for (auto y = frameRect.top(); y < frameRect.bottom(); y += tile) {
			for (auto x = frameRect.left(); x < frameRect.right(); x += tile) {
				const auto odd = (((x - frameRect.left()) / tile) + ((y - frameRect.top()) / tile)) % 2;
				p.fillRect(x, y, tile, tile, odd ? c2 : c1);
			}
		}
		p.drawPixmap(imgRect, _pixmap);
		p.restore();

		p.setPen(QPen(_dark ? QColor(255, 255, 255, 28) : QColor(15, 23, 42, 24), 1.0));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(QRectF(frameRect).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);

		if (!_metaText.isEmpty()) {
			const auto metaRect = QRect(16, height() - footerH - 4, width() - 32, 26);
			auto font = this->font();
			font.setPointSizeF(9.5);
			p.setFont(font);
			p.setPen(_dark ? QColor(0x94, 0xa3, 0xb8) : QColor(0x47, 0x55, 0x69));
			p.drawText(metaRect, Qt::AlignCenter, _metaText);
		}
	}

private:
	QPixmap _pixmap;
	QString _metaText;
	bool _dark = true;
};

class HistoryLineEdit final : public QLineEdit {
public:
	explicit HistoryLineEdit(QWidget *parent)
	: QLineEdit(parent) {
	}

	void pushHistory(const QString &cmd) {
		if (cmd.isEmpty()) {
			return;
		}
		if (_history.empty() || _history.back() != cmd) {
			_history.push_back(cmd);
			if (_history.size() > 100) {
				_history.erase(_history.begin());
			}
		}
		_index = int(_history.size());
	}

protected:
	void keyPressEvent(QKeyEvent *e) override {
		if (e->key() == Qt::Key_Up && !_history.empty()) {
			if (_index > 0) {
				--_index;
			}
			setText(_history[_index]);
			return;
		}
		if (e->key() == Qt::Key_Down && !_history.empty()) {
			if (_index < int(_history.size()) - 1) {
				++_index;
				setText(_history[_index]);
			} else {
				_index = int(_history.size());
				clear();
			}
			return;
		}
		QLineEdit::keyPressEvent(e);
	}

private:
	std::vector<QString> _history;
	int _index = 0;
};

class DevToolsPanel final : public RpWidget {
public:
	struct Callbacks {
		Fn<void(QByteArray)> evalJs;
		Fn<void()> openNativeDevTools;
		Fn<void()> requestClose;
		Fn<void()> ensureWindowActive;
		Fn<void(QString)> showToast;
	};

	explicit DevToolsPanel(QWidget *parent, Callbacks callbacks)
	: RpWidget(parent)
	, _callbacks(std::move(callbacks)) {
		buildUi();
		refreshTheme();
		installFocusHelper(this);
	}

	[[nodiscard]] static QByteArray InitHookScript() {
		return QByteArray(R"JS(
(function() {
	if (window.__tgDevToolsInstalled) return;
	window.__tgDevToolsInstalled = true;
	const send = function(payload) {
		try {
			if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
				window.chrome.webview.postMessage(JSON.stringify(["__tg_devtools__", payload]));
			}
		} catch (_) {}
	};
	const fmt = function(val, depth) {
		if (depth > 3) return "[...]";
		if (val === null) return "null";
		if (val === undefined) return "undefined";
		const t = typeof val;
		if (t === "string") return val;
		if (t === "number" || t === "boolean" || t === "bigint" || t === "symbol") return String(val);
		if (t === "function") return "[Function " + (val.name || "anonymous") + "]";
		if (val instanceof Error) return (val.stack || val.message || String(val));
		try {
			const seen = new WeakSet();
			const s = JSON.stringify(val, function(_, v) {
				if (typeof v === "object" && v !== null) {
					if (seen.has(v)) return "[Circular]";
					seen.add(v);
				}
				if (typeof v === "bigint") return v.toString();
				return v;
			}, 2);
			return s && s.length > 8192 ? s.slice(0, 8192) + "...(truncated)" : (s || String(val));
		} catch (_) {
			try { return String(val); } catch (__) { return "[Object]"; }
		}
	};
	["log", "info", "warn", "error", "debug"].forEach(function(lvl) {
		const orig = console[lvl];
		if (typeof orig !== "function") return;
		console[lvl] = function() {
			try {
				const parts = [];
				for (let i = 0; i < arguments.length; ++i) {
					parts.push(fmt(arguments[i], 0));
				}
				send({ type: "console", level: lvl, text: parts.join(" ") });
			} catch (_) {}
			return orig.apply(console, arguments);
		};
	});
	window.addEventListener("error", function(ev) {
		try {
			const loc = ev.filename ? (" (" + ev.filename + ":" + ev.lineno + ":" + ev.colno + ")") : "";
			send({ type: "console", level: "error", text: (ev.message || "Script error") + loc });
		} catch (_) {}
	});
	window.addEventListener("unhandledrejection", function(ev) {
		try {
			send({ type: "console", level: "error", text: "Unhandled Promise Rejection: " + fmt(ev.reason, 0) });
		} catch (_) {}
	});
	const serializeBody = function(body) {
		if (body == null) return "";
		if (typeof body === "string") return body.slice(0, 65536);
		if (body instanceof URLSearchParams) return body.toString().slice(0, 65536);
		if (body instanceof FormData) {
			const out = [];
			body.forEach(function(v, k) {
				out.push(k + "=" + (typeof v === "string" ? v : "[File " + (v && v.name ? v.name : "") + "]"));
			});
			return out.join("&").slice(0, 65536);
		}
		if (body instanceof ArrayBuffer || ArrayBuffer.isView(body)) {
			return "[Binary " + (body.byteLength || 0) + " bytes]";
		}
		try { return String(body).slice(0, 65536); } catch (_) { return ""; }
	};
	const resolveUrl = function(raw) {
		try { return new URL(String(raw), location.href).href; } catch (_) { return String(raw || ""); }
	};
	if (typeof window.fetch === "function") {
		const origFetch = window.fetch;
		window.fetch = function(input, init) {
			try {
				const url = resolveUrl(typeof input === "string" ? input : (input && input.url ? input.url : input));
				const method = ((init && init.method) || (input && input.method) || "GET").toUpperCase();
				if (init && init.body !== undefined && init.body !== null) {
					send({ type: "req_body", method: method, url: url, body: serializeBody(init.body) });
				}
			} catch (_) {}
			return origFetch.apply(this, arguments);
		};
	}
	if (window.XMLHttpRequest && XMLHttpRequest.prototype) {
		const origOpen = XMLHttpRequest.prototype.open;
		const origSend = XMLHttpRequest.prototype.send;
		XMLHttpRequest.prototype.open = function(method, url) {
			this.__tgDtMethod = String(method || "GET").toUpperCase();
			this.__tgDtUrl = resolveUrl(url);
			return origOpen.apply(this, arguments);
		};
		XMLHttpRequest.prototype.send = function(body) {
			try {
				if (body !== undefined && body !== null && this.__tgDtUrl) {
					send({ type: "req_body", method: this.__tgDtMethod || "POST", url: this.__tgDtUrl, body: serializeBody(body) });
				}
			} catch (_) {}
			return origSend.apply(this, arguments);
		};
	}
})();
)JS");
	}

	[[nodiscard]] static QByteArray SnapshotStorageScript() {
		return QByteArray(R"JS(
(function() {
	try {
		const readStore = function(s) {
			const res = {};
			if (!s) return res;
			for (let i = 0; i < s.length; ++i) {
				const k = s.key(i);
				if (k !== null) res[k] = s.getItem(k);
			}
			return res;
		};
		const wa = (window.Telegram && window.Telegram.WebApp) ? window.Telegram.WebApp : null;
		const payload = {
			type: "storage",
			url: String(location.href || ""),
			title: String(document.title || ""),
			cookie: String(document.cookie || ""),
			localStorage: readStore(window.localStorage),
			sessionStorage: readStore(window.sessionStorage),
			tg: wa ? {
				version: wa.version || "",
				platform: wa.platform || "",
				colorScheme: wa.colorScheme || "",
				initData: wa.initData || "",
				initDataUnsafe: wa.initDataUnsafe || {}
			} : null
		};
		if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
			window.chrome.webview.postMessage(JSON.stringify(["__tg_devtools__", payload]));
		}
	} catch (e) {
		if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
			window.chrome.webview.postMessage(JSON.stringify(["__tg_devtools__", { type: "console", level: "error", text: "Storage read error: " + String(e) }]));
		}
	}
})();
)JS");
	}

	[[nodiscard]] static QByteArray SnapshotDomScript() {
		return QByteArray(R"JS(
(function() {
	try {
		const html = document.documentElement ? document.documentElement.outerHTML : "";
		if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
			window.chrome.webview.postMessage(JSON.stringify(["__tg_devtools__", {
				type: "dom",
				url: String(location.href || ""),
				html: html.slice(0, 2097152)
			}]));
		}
	} catch (e) {
		if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
			window.chrome.webview.postMessage(JSON.stringify(["__tg_devtools__", { type: "console", level: "error", text: "DOM snapshot error: " + String(e) }]));
		}
	}
})();
)JS");
	}

	[[nodiscard]] static QByteArray WrapEvalScript(const QString &code) {
		const auto encoded = QJsonDocument(QJsonArray{ code }).toJson(
			QJsonDocument::Compact);
		return QByteArray(R"JS(
(function() {
	const send = function(text, isError) {
		try {
			if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
				window.chrome.webview.postMessage(JSON.stringify(["__tg_devtools__", { type: "eval", text: text, error: !!isError }]));
			}
		} catch (_) {}
	};
	const fmt = function(v) {
		if (v === undefined) return "undefined";
		if (v === null) return "null";
		if (typeof v === "string") return v;
		try { return JSON.stringify(v, null, 2); } catch (_) { return String(v); }
	};
	try {
		const code = )JS") + encoded + QByteArray(R"JS([0];
		const res = (0, eval)(code);
		if (res && typeof res.then === "function") {
			res.then(function(v) { send(fmt(v), false); }, function(e) { send(String(e && e.stack ? e.stack : e), true); });
		} else {
			send(fmt(res), false);
		}
	} catch (e) {
		send(String(e && e.stack ? e.stack : e), true);
	}
})();
)JS");
	}

	void setCurrentUrl(const QString &url) {
		_currentUrl = url;
		updateStatusBar();
	}

	void recordRequestBodyFromJs(
			const QString &method,
			const QString &url,
			const QString &body) {
		if (url.isEmpty() || body.isEmpty()) {
			return;
		}
		const auto key = method.toUpper() + u" "_q + url;
		_pendingRequestBodies[key] = body;
		if (_pendingRequestBodies.size() > 256) {
			_pendingRequestBodies.clear();
			_pendingRequestBodies[key] = body;
		}
		for (auto it = _requests.rbegin(); it != _requests.rend(); ++it) {
			if (it->url == url
				&& it->method.compare(method, Qt::CaseInsensitive) == 0
				&& it->requestBody.isEmpty()) {
				it->requestBody = body;
				if (_selectedRequestId == it->id) {
					updateNetworkDetails();
				}
				break;
			}
		}
	}

	void addNetworkEvent(Webview::NetworkResourceEvent event) {
		auto entry = RequestEntry();
		entry.id = ++_nextRequestId;
		entry.timestamp = QTime::currentTime().toString(u"HH:mm:ss"_q);
		entry.url = QString::fromStdString(event.url);
		entry.method = QString::fromStdString(event.method).toUpper();
		if (entry.method.isEmpty()) {
			entry.method = u"GET"_q;
		}
		entry.statusCode = event.statusCode;
		entry.statusText = QString::fromStdString(event.statusText);
		entry.mimeType = QString::fromStdString(event.mimeType).trimmed().toLower();
		entry.responseSize = event.responseSize;
		entry.responseBody = QByteArray(
			event.responseBody.data(),
			int(event.responseBody.size()));
		entry.responseBodyTruncated = event.responseBodyTruncated;
		entry.responseBodyLoaded = event.responseBodyLoaded;
		entry.requestBody = QString::fromUtf8(
			event.requestBody.data(),
			int(event.requestBody.size()));
		if (entry.requestBody.isEmpty()) {
			const auto key = entry.method + u" "_q + entry.url;
			if (const auto it = _pendingRequestBodies.find(key)
				; it != _pendingRequestBodies.end()) {
				entry.requestBody = it->second;
				_pendingRequestBodies.erase(it);
			}
		}
		entry.requestHeaders.reserve(event.requestHeaders.size());
		for (const auto &h : event.requestHeaders) {
			entry.requestHeaders.push_back({
				QString::fromStdString(h.name),
				QString::fromStdString(h.value),
			});
		}
		entry.responseHeaders.reserve(event.responseHeaders.size());
		for (const auto &h : event.responseHeaders) {
			entry.responseHeaders.push_back({
				QString::fromStdString(h.name),
				QString::fromStdString(h.value),
			});
		}
		entry.kind = ClassifyResource(entry.url, entry.mimeType);

		_requests.push_back(entry);
		while (_requests.size() > kMaxRequests) {
			_requests.pop_front();
		}

		if (entry.responseBodyLoaded && !entry.responseBody.isEmpty()) {
			upsertFileFromRequest(entry);
		}

		updateTabCounts();
		appendOrRefreshNetworkList(entry);
		updateStatusBar();
		if (_filesDirty && _currentTab == 1) {
			rebuildFilesTree();
		}
	}

	void addConsoleMessage(const QString &level, const QString &text) {
		auto item = ConsoleEntry{
			.timestamp = QTime::currentTime().toString(u"HH:mm:ss.zzz"_q),
			.level = level.toLower(),
			.text = text,
		};
		_consoleEntries.push_back(std::move(item));
		while (_consoleEntries.size() > kMaxConsoleEntries) {
			_consoleEntries.pop_front();
		}
		updateTabCounts();
		rebuildConsoleView();
		updateStatusBar();
	}

	void handleEvalResult(const QString &text, bool isError) {
		addConsoleMessage(isError ? u"error"_q : u"result"_q, text);
	}

	void handleDomSnapshot(const QString &url, const QString &html) {
		const auto key = u"__dom__://document.html"_q;
		auto file = FileEntry();
		file.key = key;
		file.host = u"DOM (живой HTML)"_q;
		file.displayPath = u"document.documentElement.outerHTML"_q;
		file.url = url.isEmpty() ? _currentUrl : url;
		file.mimeType = u"text/html"_q;
		file.kind = u"html"_q;
		file.data = html.toUtf8();
		file.truncated = false;
		_files[key] = std::move(file);
		updateTabCounts();
		rebuildFilesTree();
		selectFileByKey(key);
		notify(u"DOM-снимок обновлён"_q);
	}

	void handleStorageSnapshot(const QJsonObject &snapshot) {
		_lastStorageJson = snapshot;
		_lastInitData = snapshot.value(u"tg"_q).toObject()
			.value(u"initData"_q).toString();
		const auto url = snapshot.value(u"url"_q).toString();
		if (!url.isEmpty()) {
			_currentUrl = url;
		}
		renderStorageView();
		updateStatusBar();
	}

	void requestStorageRefresh() {
		if (_callbacks.evalJs) {
			_callbacks.evalJs(SnapshotStorageScript());
		}
	}

	void clearAll() {
		_requests.clear();
		_files.clear();
		_consoleEntries.clear();
		_pendingRequestBodies.clear();
		_selectedRequestId = 0;
		_selectedFileKey.clear();
		_dataUrlCounter = 0;
		_networkTree->clear();
		_filesTree->clear();
		_netDetailsEdit->setContentText(u"Выберите запрос в списке слева"_q, DevHighlightMode::Plain);
		_netImageCanvas->clearImage();
		_netImageCanvas->hide();
		_netDetailsEdit->show();
		updateNetSummaryBanner(nullptr);
		_fileViewerEdit->setContentText(u"Выберите файл в списке слева"_q, DevHighlightMode::Plain);
		_fileImageCanvas->clearImage();
		_fileImageCanvas->hide();
		_fileViewerEdit->show();
		_fileInfoLabel->setText(u"Выберите файл для просмотра"_q);
		_consoleView->setContentText(QString(), DevHighlightMode::Console);
		updateMatchBadge(_netFindCountLabel, 0, 0);
		updateMatchBadge(_fileFindCountLabel, 0, 0);
		updateTabCounts();
		updateStatusBar();
	}

	void refreshTheme() {
		const auto bg = st::windowBg->c;
		const auto fg = st::windowFg->c;
		const auto subFg = st::windowSubTextFg->c;
		const auto rawAccent = st::windowBgActive->c;
		const auto isDark = (bg.lightness() < 128);
		const auto accent = (rawAccent.saturation() < 55)
			? (isDark ? QColor(0x3b, 0x82, 0xf6) : QColor(0x25, 0x63, 0xeb))
			: rawAccent;
		const auto accentFg = QColor(0xff, 0xff, 0xff);
		const auto rootBg = isDark ? bg.darker(112) : bg;
		const auto headerBg = isDark ? bg.lighter(108) : bg.darker(103);
		const auto toolbarBg = isDark ? bg.lighter(104) : bg.darker(102);
		const auto editorBg = isDark ? bg.darker(126) : QColor(0xff, 0xff, 0xff);
		const auto inputBg = isDark ? bg.darker(122) : QColor(0xff, 0xff, 0xff);
		const auto altRowBg = isDark ? QColor(255, 255, 255, 7) : QColor(15, 23, 42, 7);
		const auto hoverBg = isDark ? QColor(255, 255, 255, 16) : QColor(15, 23, 42, 12);
		const auto border = isDark ? QColor(255, 255, 255, 22) : QColor(15, 23, 42, 20);
		const auto borderStrong = isDark ? QColor(255, 255, 255, 36) : QColor(15, 23, 42, 34);
		const auto selBg = QColor(accent.red(), accent.green(), accent.blue(), isDark ? 48 : 34);
		const auto pillActiveBg = QColor(accent.red(), accent.green(), accent.blue(), isDark ? 44 : 30);
		const auto accentSoftFg = isDark ? accent.lighter(145) : accent.darker(115);
		const auto accentHover = isDark ? accent.lighter(114) : accent.darker(110);
		const auto rowSep = isDark ? QColor(255, 255, 255, 10) : QColor(15, 23, 42, 10);

		const auto rgba = [](QColor c) {
			return u"rgba(%1,%2,%3,%4)"_q
				.arg(c.red())
				.arg(c.green())
				.arg(c.blue())
				.arg(c.alpha());
		};
		const auto hex = [](QColor c) {
			return c.name(QColor::HexRgb);
		};

		auto css = QString(R"(
			QWidget#tgDevToolsRoot {
				background: __ROOT_BG__;
				color: __FG__;
			}
			QWidget#tgDevHeader {
				background: __HEADER_BG__;
				border-bottom: 1px solid __BORDER__;
			}
			QWidget#tgDevToolbar {
				background: __TOOLBAR_BG__;
				border-bottom: 1px solid __BORDER__;
			}
			QWidget#tgDevSummaryBar {
				background: __HEADER_BG__;
				border-bottom: 1px solid __BORDER__;
			}
			QWidget#tgDevStatusBar {
				background: __HEADER_BG__;
				border-top: 1px solid __BORDER__;
			}
			QPushButton {
				background: transparent;
				color: __SUB_FG__;
				border: 1px solid transparent;
				border-radius: 8px;
				padding: 6px 12px;
				font-size: 13px;
				font-weight: 500;
			}
			QPushButton:hover {
				background: __HOVER_BG__;
				color: __FG__;
			}
			QPushButton[tab="true"] {
				padding: 6px 13px;
				border-radius: 8px;
				font-size: 13px;
				font-weight: 600;
			}
			QPushButton[tab="true"][active="true"] {
				background: __PILL_ACTIVE_BG__;
				color: __ACCENT_SOFT_FG__;
				border: 1px solid __ACCENT__;
			}
			QPushButton[pill="true"] {
				border: 1px solid __BORDER__;
				border-radius: 7px;
				padding: 4px 10px;
				font-size: 12px;
				font-weight: 500;
				color: __SUB_FG__;
			}
			QPushButton[pill="true"]:hover {
				border-color: __BORDER_STRONG__;
				color: __FG__;
				background: __HOVER_BG__;
			}
			QPushButton[pill="true"][active="true"] {
				background: __PILL_ACTIVE_BG__;
				color: __ACCENT_SOFT_FG__;
				border-color: __ACCENT__;
				font-weight: 600;
			}
			QPushButton[accent="true"] {
				background: __ACCENT__;
				color: __ACCENT_FG__;
				border: 1px solid __ACCENT__;
				border-radius: 8px;
				padding: 5px 13px;
				font-size: 12.5px;
				font-weight: 600;
			}
			QPushButton[accent="true"]:hover {
				background: __ACCENT_HOVER__;
				border-color: __ACCENT_HOVER__;
				color: __ACCENT_FG__;
			}
			QPushButton[danger="true"] {
				border: 1px solid rgba(248,113,113,90);
				color: #f87171;
			}
			QPushButton[danger="true"][active="true"] {
				background: rgba(239,68,68,55);
				border-color: #ef4444;
				color: #fca5a5;
			}
			QLineEdit {
				background: __INPUT_BG__;
				color: __FG__;
				border: 1px solid __BORDER__;
				border-radius: 8px;
				padding: 6px 11px;
				font-size: 13px;
				selection-background-color: __ACCENT__;
				selection-color: __ACCENT_FG__;
			}
			QLineEdit:hover {
				border-color: __BORDER_STRONG__;
			}
			QLineEdit:focus {
				border-color: __ACCENT__;
			}
			QTreeWidget {
				background: __ROOT_BG__;
				alternate-background-color: __ALT_ROW_BG__;
				color: __FG__;
				border: none;
				outline: none;
				font-size: 12.5px;
			}
			QTreeWidget::item {
				padding: 6px 8px;
				border-bottom: 1px solid __ROW_SEP__;
			}
			QTreeWidget::item:hover {
				background: __HOVER_BG__;
			}
			QTreeWidget::item:selected {
				background: __SEL_BG__;
				color: __FG__;
			}
			QHeaderView::section {
				background: __HEADER_BG__;
				color: __SUB_FG__;
				border: none;
				border-right: 1px solid __BORDER__;
				border-bottom: 1px solid __BORDER__;
				padding: 7px 8px;
				font-size: 11.5px;
				font-weight: 700;
			}
			QPlainTextEdit {
				background: __EDITOR_BG__;
				color: __FG__;
				border: none;
				selection-background-color: __ACCENT__;
				selection-color: __ACCENT_FG__;
			}
			QLabel {
				color: __SUB_FG__;
				font-size: 12px;
			}
			QLabel#tgDevBadge {
				border-radius: 5px;
				padding: 2px 7px;
				font-size: 11.5px;
				font-weight: 700;
			}
			QLabel#tgDevTitle {
				color: __FG__;
				font-size: 12.5px;
				font-weight: 600;
			}
			QLabel#tgDevMatchCount {
				color: __SUB_FG__;
				font-size: 11.5px;
				padding: 0 4px;
			}
			QSplitter::handle {
				background: __BORDER__;
				height: 4px;
				width: 4px;
			}
			QSplitter::handle:hover {
				background: __ACCENT__;
			}
			QScrollArea {
				background: __EDITOR_BG__;
				border: none;
			}
			QScrollBar:vertical, QScrollBar:horizontal {
				background: transparent;
				width: 8px;
				height: 8px;
				margin: 1px;
			}
			QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
				background: __BORDER_STRONG__;
				border-radius: 4px;
				min-height: 28px;
				min-width: 28px;
			}
			QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover {
				background: __ACCENT__;
			}
			QScrollBar::add-line, QScrollBar::sub-line,
			QScrollBar::add-page, QScrollBar::sub-page {
				background: transparent;
				height: 0px;
				width: 0px;
			}
		)");
		css.replace(u"__ROOT_BG__"_q, hex(rootBg));
		css.replace(u"__FG__"_q, hex(fg));
		css.replace(u"__HEADER_BG__"_q, hex(headerBg));
		css.replace(u"__TOOLBAR_BG__"_q, hex(toolbarBg));
		css.replace(u"__BORDER_STRONG__"_q, rgba(borderStrong));
		css.replace(u"__BORDER__"_q, rgba(border));
		css.replace(u"__HOVER_BG__"_q, rgba(hoverBg));
		css.replace(u"__ACCENT_SOFT_FG__"_q, hex(accentSoftFg));
		css.replace(u"__ACCENT_HOVER__"_q, hex(accentHover));
		css.replace(u"__ACCENT_FG__"_q, hex(accentFg));
		css.replace(u"__ACCENT__"_q, hex(accent));
		css.replace(u"__SUB_FG__"_q, hex(subFg));
		css.replace(u"__INPUT_BG__"_q, hex(inputBg));
		css.replace(u"__SEL_BG__"_q, rgba(selBg));
		css.replace(u"__PILL_ACTIVE_BG__"_q, rgba(pillActiveBg));
		css.replace(u"__ALT_ROW_BG__"_q, rgba(altRowBg));
		css.replace(u"__EDITOR_BG__"_q, hex(editorBg));
		css.replace(u"__ROW_SEP__"_q, rgba(rowSep));

		setStyleSheet(css);
		_isDarkTheme = isDark;
		_accentColor = accent;
		if (_netDetailsEdit) {
			_netDetailsEdit->updateThemeColors(isDark, editorBg, accent);
		}
		if (_fileViewerEdit) {
			_fileViewerEdit->updateThemeColors(isDark, editorBg, accent);
		}
		if (_consoleView) {
			_consoleView->updateThemeColors(isDark, editorBg, accent);
		}
		if (_storageView) {
			_storageView->updateThemeColors(isDark, editorBg, accent);
		}
		if (_netImageCanvas) {
			_netImageCanvas->setDarkTheme(isDark);
		}
		if (_fileImageCanvas) {
			_fileImageCanvas->setDarkTheme(isDark);
		}
		if (!_requests.empty()) {
			rebuildNetworkList();
			updateNetworkDetails();
		}
		if (!_consoleEntries.empty()) {
			rebuildConsoleView();
		}
		updateStatusBar();
		update();
	}

protected:
	void resizeEvent(QResizeEvent *e) override {
		RpWidget::resizeEvent(e);
		const auto orient = (width() >= 760) ? Qt::Horizontal : Qt::Vertical;
		const auto applySplit = [&](QSplitter *sp) {
			if (!sp || sp->orientation() == orient) {
				return;
			}
			sp->setOrientation(orient);
			if (orient == Qt::Horizontal) {
				const auto left = std::max(360, int(width() * 0.44));
				sp->setSizes({ left, std::max(360, width() - left) });
			} else {
				const auto top = std::max(220, int(height() * 0.45));
				sp->setSizes({ top, std::max(220, height() - top) });
			}
		};
		applySplit(_netSplitter);
		applySplit(_filesSplitter);
	}

private:
	static constexpr auto kMaxRequests = size_t(600);
	static constexpr auto kMaxConsoleEntries = size_t(600);

	struct RequestEntry {
		uint64 id = 0;
		QString timestamp;
		QString url;
		QString method;
		int statusCode = 0;
		QString statusText;
		QString mimeType;
		QString kind;
		std::vector<std::pair<QString, QString>> requestHeaders;
		std::vector<std::pair<QString, QString>> responseHeaders;
		QString requestBody;
		QByteArray responseBody;
		qint64 responseSize = 0;
		bool responseBodyTruncated = false;
		bool responseBodyLoaded = false;
	};

	struct FileEntry {
		QString key;
		QString host;
		QString displayPath;
		QString url;
		QString mimeType;
		QString kind;
		QByteArray data;
		bool truncated = false;
	};

	struct ConsoleEntry {
		QString timestamp;
		QString level;
		QString text;
	};

	class FocusActivator final : public QObject {
	public:
		FocusActivator(QObject *parent, Fn<void()> activate)
		: QObject(parent)
		, _activate(std::move(activate)) {
		}

	protected:
		bool eventFilter(QObject *obj, QEvent *event) override {
			if (event->type() == QEvent::MouseButtonPress && _activate) {
				if (qobject_cast<QLineEdit*>(obj)
					|| qobject_cast<QPlainTextEdit*>(obj)
					|| qobject_cast<QTreeWidget*>(obj)) {
					const auto target = QPointer<QWidget>(qobject_cast<QWidget*>(obj));
					const auto activate = _activate;
					QTimer::singleShot(0, obj, [target, activate] {
						if (target && target->window() && target->window()->windowHandle()
							&& !target->window()->windowHandle()->isActive()) {
							activate();
							target->setFocus();
						}
					});
				}
			}
			return QObject::eventFilter(obj, event);
		}

	private:
		Fn<void()> _activate;
	};

	[[nodiscard]] static QFont MonospaceFont() {
		const auto db = QFontDatabase();
		const auto families = db.families();
		for (const auto &preferred : {
				u"Cascadia Code"_q,
				u"JetBrains Mono"_q,
				u"Consolas"_q,
				u"Fira Code"_q }) {
			if (families.contains(preferred, Qt::CaseInsensitive)) {
				auto font = QFont(preferred);
				font.setPointSizeF(10.5);
				return font;
			}
		}
		auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
		font.setPointSizeF(10.5);
		return font;
	}

	[[nodiscard]] static QString FormatBytes(qint64 bytes) {
		if (bytes <= 0) {
			return u"—"_q;
		} else if (bytes < 1024) {
			return u"%1 B"_q.arg(bytes);
		} else if (bytes < 1024 * 1024) {
			return u"%1 KB"_q.arg(bytes / 1024.0, 0, 'f', 1);
		}
		return u"%1 MB"_q.arg(bytes / (1024.0 * 1024.0), 0, 'f', 2);
	}

	[[nodiscard]] static QString ClassifyResource(
			const QString &url,
			const QString &mime) {
		if (url.startsWith(u"data:image/"_q, Qt::CaseInsensitive)) {
			return u"img"_q;
		}
		const auto parsed = QUrl(url);
		const auto path = parsed.path().toLower();
		if (mime.contains(u"json"_q) || path.endsWith(u".json"_q)) {
			return u"json"_q;
		} else if (mime.contains(u"javascript"_q)
			|| mime.contains(u"ecmascript"_q)
			|| path.endsWith(u".js"_q)
			|| path.endsWith(u".mjs"_q)) {
			return u"js"_q;
		} else if (mime.contains(u"css"_q) || path.endsWith(u".css"_q)) {
			return u"css"_q;
		} else if (mime.contains(u"html"_q)
			|| path.endsWith(u".html"_q)
			|| path.endsWith(u".htm"_q)) {
			return u"html"_q;
		} else if (mime.startsWith(u"image/"_q)
			|| path.endsWith(u".png"_q)
			|| path.endsWith(u".jpg"_q)
			|| path.endsWith(u".jpeg"_q)
			|| path.endsWith(u".webp"_q)
			|| path.endsWith(u".gif"_q)
			|| path.endsWith(u".svg"_q)
			|| path.endsWith(u".ico"_q)) {
			return u"img"_q;
		} else if (mime.startsWith(u"font/"_q)
			|| path.endsWith(u".woff2"_q)
			|| path.endsWith(u".woff"_q)
			|| path.endsWith(u".ttf"_q)) {
			return u"font"_q;
		} else if (mime.startsWith(u"video/"_q) || mime.startsWith(u"audio/"_q)) {
			return u"media"_q;
		} else if (mime.contains(u"wasm"_q) || path.endsWith(u".wasm"_q)) {
			return u"wasm"_q;
		} else if (mime.startsWith(u"text/"_q) || mime.contains(u"xml"_q)) {
			return u"text"_q;
		}
		return u"other"_q;
	}

	[[nodiscard]] static DevHighlightMode ModeForKind(
			const QString &kind,
			const QString &mime) {
		if (kind == u"json"_q || mime.contains(u"json"_q)) {
			return DevHighlightMode::Json;
		} else if (kind == u"html"_q || mime.contains(u"html"_q) || mime.contains(u"xml"_q) || mime.contains(u"svg"_q)) {
			return DevHighlightMode::Html;
		} else if (kind == u"js"_q || kind == u"css"_q || mime.contains(u"javascript"_q) || mime.contains(u"css"_q)) {
			return DevHighlightMode::Code;
		}
		return DevHighlightMode::Plain;
	}

	[[nodiscard]] static bool IsImagePayload(
			const QString &mime,
			const QString &kind) {
		return (kind == u"img"_q || mime.startsWith(u"image/"_q))
			&& !mime.contains(u"svg"_q);
	}

	[[nodiscard]] static QByteArray DecodeDataUrlPayload(const QString &url) {
		if (!url.startsWith(u"data:"_q, Qt::CaseInsensitive)) {
			return {};
		}
		const auto comma = url.indexOf(QLatin1Char(','));
		if (comma <= 5) {
			return {};
		}
		const auto meta = url.mid(5, comma - 5);
		const auto payload = url.mid(comma + 1).toLatin1();
		if (meta.contains(u";base64"_q, Qt::CaseInsensitive)) {
			return QByteArray::fromBase64(payload);
		}
		return QByteArray::fromPercentEncoding(payload);
	}

	[[nodiscard]] static QString FormatDisplayUrl(const QString &url) {
		if (url.startsWith(u"data:"_q, Qt::CaseInsensitive)) {
			const auto comma = url.indexOf(QLatin1Char(','));
			const auto header = (comma > 0) ? url.left(comma) : url.left(48);
			return header + u" (встроенный ресурс)"_q;
		}
		const auto parsed = QUrl(url);
		auto path = parsed.path();
		if (path.isEmpty()) {
			path = u"/"_q;
		}
		if (parsed.hasQuery()) {
			path += u"?"_q + parsed.query();
		}
		if (!parsed.host().isEmpty()) {
			return path + u"   ·   "_q + parsed.host();
		}
		return url;
	}

	[[nodiscard]] static bool IsLikelyText(
			const QByteArray &data,
			const QString &mime,
			const QString &kind) {
		if (kind == u"json"_q
			|| kind == u"js"_q
			|| kind == u"css"_q
			|| kind == u"html"_q
			|| kind == u"text"_q
			|| mime.startsWith(u"text/"_q)
			|| mime.contains(u"json"_q)
			|| mime.contains(u"javascript"_q)
			|| mime.contains(u"xml"_q)
			|| mime.contains(u"svg"_q)
			|| mime.contains(u"x-www-form-urlencoded"_q)) {
			return true;
		}
		const auto sample = std::min(data.size(), 512);
		auto nonText = 0;
		for (auto i = 0; i < sample; ++i) {
			const auto c = uchar(data[i]);
			if (c == 0) {
				return false;
			}
			if (c < 9 || (c > 13 && c < 32)) {
				++nonText;
			}
		}
		return (sample == 0) || (nonText * 10 < sample);
	}

	[[nodiscard]] static QString BeautifyBasicCode(const QString &src, const QString &kind) {
		if (src.size() > 300000) {
			return src;
		}
		if (kind == u"html"_q) {
			auto out = QString();
			out.reserve(src.size() + src.size() / 8);
			for (auto i = 0; i < src.size(); ++i) {
				out.append(src[i]);
				if (src[i] == QLatin1Char('>') && i + 1 < src.size() && src[i + 1] == QLatin1Char('<')) {
					out.append(QLatin1Char('\n'));
				}
			}
			return out;
		}
		auto out = QString();
		out.reserve(src.size() + src.size() / 6);
		auto indent = 0;
		auto inStr = QChar();
		auto escaped = false;
		const auto addIndent = [&](int level) {
			for (auto k = 0; k < std::min(level, 16); ++k) {
				out.append(u"  "_q);
			}
		};
		for (auto i = 0; i < src.size(); ++i) {
			const auto ch = src[i];
			if (!inStr.isNull()) {
				out.append(ch);
				if (escaped) {
					escaped = false;
				} else if (ch == QLatin1Char('\\')) {
					escaped = true;
				} else if (ch == inStr) {
					inStr = QChar();
				}
				continue;
			}
			if (ch == QLatin1Char('"') || ch == QLatin1Char('\'') || ch == QLatin1Char('`')) {
				inStr = ch;
				out.append(ch);
			} else if (ch == QLatin1Char('{')) {
				out.append(u" {\n"_q);
				++indent;
				addIndent(indent);
			} else if (ch == QLatin1Char('}')) {
				indent = std::max(0, indent - 1);
				out.append(QLatin1Char('\n'));
				addIndent(indent);
				out.append(ch);
				if (i + 1 < src.size() && src[i + 1] != QLatin1Char(';') && src[i + 1] != QLatin1Char(',') && src[i + 1] != QLatin1Char(')')) {
					out.append(QLatin1Char('\n'));
					addIndent(indent);
				}
			} else if (ch == QLatin1Char(';')) {
				out.append(u";\n"_q);
				addIndent(indent);
			} else {
				out.append(ch);
			}
		}
		return out;
	}

	[[nodiscard]] static QString FormatBodyForView(
			const QByteArray &data,
			const QString &mime,
			const QString &kind,
			bool truncated,
			bool pretty) {
		if (data.isEmpty()) {
			return u"(пустой ответ)"_q;
		}
		auto suffix = truncated
			? u"\n\n--- [обрезано до 2 МБ] ---"_q
			: QString();
		if (IsLikelyText(data, mime, kind)) {
			if (kind == u"json"_q || mime.contains(u"json"_q)) {
				auto err = QJsonParseError();
				const auto doc = QJsonDocument::fromJson(data, &err);
				if (err.error == QJsonParseError::NoError && !doc.isNull()) {
					return QString::fromUtf8(doc.toJson(pretty
						? QJsonDocument::Indented
						: QJsonDocument::Compact)) + suffix;
				}
			}
			auto text = QString::fromUtf8(data);
			if (pretty && (kind == u"js"_q || kind == u"css"_q || kind == u"html"_q)) {
				const auto lines = text.count(QLatin1Char('\n'));
				if (lines < 8 && text.size() > 300) {
					text = BeautifyBasicCode(text, kind);
				}
			}
			return text + suffix;
		}
		const auto limit = std::min(data.size(), 4096);
		auto hexLines = QStringList();
		hexLines.push_back(u"Бинарные данные (%1, MIME: %2)"_q.arg(
			FormatBytes(data.size()),
			mime.isEmpty() ? u"unknown"_q : mime));
		hexLines.push_back(QString());
		for (auto off = 0; off < limit; off += 16) {
			auto hexPart = QString();
			auto asciiPart = QString();
			for (auto i = 0; i < 16; ++i) {
				if (off + i < limit) {
					const auto b = uchar(data[off + i]);
					hexPart += u"%1 "_q.arg(b, 2, 16, QLatin1Char('0'));
					asciiPart += (b >= 32 && b < 127)
						? QChar(b)
						: QLatin1Char('.');
				} else {
					hexPart += u"   "_q;
				}
			}
			hexLines.push_back(u"%1  %2 |%3|"_q
				.arg(off, 6, 16, QLatin1Char('0'))
				.arg(hexPart)
				.arg(asciiPart));
		}
		if (data.size() > limit) {
			hexLines.push_back(u"\n... показано %1 из %2"_q.arg(
				FormatBytes(limit),
				FormatBytes(data.size())));
		}
		return hexLines.join(u'\n') + suffix;
	}

	[[nodiscard]] static QString SanitizePathSegment(QString part) {
		part.replace(QRegularExpression(u"[<>:\"/\\\\|?*]"_q), u"_"_q);
		part = part.trimmed();
		if (part.isEmpty() || part == u"."_q || part == u".."_q) {
			return u"index"_q;
		}
		return part.left(80);
	}

	[[nodiscard]] static QString SuggestedFileName(const FileEntry &entry) {
		if (entry.url.startsWith(u"data:"_q, Qt::CaseInsensitive)) {
			const auto ext = entry.mimeType.contains(u"png"_q)
				? u"png"_q
				: entry.mimeType.contains(u"webp"_q)
				? u"webp"_q
				: entry.mimeType.contains(u"gif"_q)
				? u"gif"_q
				: entry.mimeType.contains(u"svg"_q)
				? u"svg"_q
				: u"jpg"_q;
			return u"embedded."_q + ext;
		}
		const auto url = QUrl(entry.url);
		auto name = QFileInfo(url.path()).fileName();
		if (name.isEmpty()) {
			if (entry.kind == u"html"_q) {
				name = u"index.html"_q;
			} else if (entry.kind == u"js"_q) {
				name = u"script.js"_q;
			} else if (entry.kind == u"css"_q) {
				name = u"style.css"_q;
			} else if (entry.kind == u"json"_q) {
				name = u"data.json"_q;
			} else {
				name = u"resource.bin"_q;
			}
		}
		return SanitizePathSegment(name);
	}

	[[nodiscard]] static QColor ColorForMethod(const QString &method, bool dark) {
		if (method == u"GET"_q) {
			return dark ? QColor(0x38, 0xbd, 0xf8) : QColor(0x02, 0x84, 0xc7);
		} else if (method == u"POST"_q) {
			return dark ? QColor(0x4a, 0xde, 0x80) : QColor(0x16, 0xa3, 0x4a);
		} else if (method == u"PUT"_q || method == u"PATCH"_q) {
			return dark ? QColor(0xfb, 0xbf, 0x24) : QColor(0xd9, 0x77, 0x06);
		} else if (method == u"DELETE"_q) {
			return dark ? QColor(0xf8, 0x71, 0x71) : QColor(0xdc, 0x26, 0x26);
		}
		return dark ? QColor(0xc0, 0x84, 0xfc) : QColor(0x7c, 0x3a, 0xed);
	}

	[[nodiscard]] static QColor ColorForStatus(int code, bool dark) {
		if (code >= 500 || code == 0) {
			return dark ? QColor(0xf8, 0x71, 0x71) : QColor(0xdc, 0x26, 0x26);
		} else if (code >= 400) {
			return dark ? QColor(0xfb, 0xbf, 0x24) : QColor(0xd9, 0x77, 0x06);
		} else if (code >= 300) {
			return dark ? QColor(0x38, 0xbd, 0xf8) : QColor(0x02, 0x84, 0xc7);
		}
		return dark ? QColor(0x4a, 0xde, 0x80) : QColor(0x16, 0xa3, 0x4a);
	}

	[[nodiscard]] static QColor ColorForKind(const QString &kind, bool dark) {
		if (kind == u"json"_q) {
			return dark ? QColor(0xfc, 0xd3, 0x4d) : QColor(0xb4, 0x53, 0x09);
		} else if (kind == u"js"_q) {
			return dark ? QColor(0xfd, 0xe0, 0x47) : QColor(0xa1, 0x62, 0x07);
		} else if (kind == u"css"_q) {
			return dark ? QColor(0x60, 0xa5, 0xfa) : QColor(0x25, 0x63, 0xeb);
		} else if (kind == u"html"_q) {
			return dark ? QColor(0xfb, 0x92, 0x3c) : QColor(0xc2, 0x41, 0x0c);
		} else if (kind == u"img"_q || kind == u"media"_q) {
			return dark ? QColor(0xe8, 0x79, 0xf9) : QColor(0xa2, 0x1c, 0xaf);
		}
		return dark ? QColor(0x94, 0xa3, 0xb8) : QColor(0x64, 0x74, 0x8b);
	}

	void installFocusHelper(QWidget *root) {
		_focusFilter = new FocusActivator(this, [=] {
			if (_callbacks.ensureWindowActive) {
				_callbacks.ensureWindowActive();
			}
		});
		root->installEventFilter(_focusFilter);
		for (const auto child : root->findChildren<QWidget*>()) {
			child->installEventFilter(_focusFilter);
		}
	}

	void setButtonActive(QPushButton *button, bool active) {
		if (!button) {
			return;
		}
		button->setProperty("active", active);
		button->style()->unpolish(button);
		button->style()->polish(button);
		button->update();
	}

	void updateMatchBadge(QLabel *label, int current, int total) {
		if (!label) {
			return;
		}
		if (total <= 0) {
			label->setText(QString());
			label->hide();
		} else {
			label->setText(u"%1 / %2"_q.arg(std::max(1, current)).arg(total));
			label->show();
		}
	}

	void buildUi() {
		setObjectName(u"tgDevToolsRoot"_q);
		auto rootLayout = new QVBoxLayout(this);
		rootLayout->setContentsMargins(0, 0, 0, 0);
		rootLayout->setSpacing(0);

		auto header = new QWidget(this);
		header->setObjectName(u"tgDevHeader"_q);
		auto headerLayout = new QHBoxLayout(header);
		headerLayout->setContentsMargins(10, 8, 10, 8);
		headerLayout->setSpacing(6);

		_tabNetBtn = new QPushButton(u"Запросы"_q, header);
		_tabFilesBtn = new QPushButton(u"Файлы"_q, header);
		_tabConsoleBtn = new QPushButton(u"Консоль"_q, header);
		_tabStorageBtn = new QPushButton(u"Данные"_q, header);
		const auto tabButtons = {
			_tabNetBtn,
			_tabFilesBtn,
			_tabConsoleBtn,
			_tabStorageBtn,
		};
		auto idx = 0;
		for (const auto btn : tabButtons) {
			btn->setProperty("tab", true);
			btn->setCursor(Qt::PointingHandCursor);
			const auto tabIdx = idx++;
			QObject::connect(btn, &QPushButton::clicked, [=] {
				switchTab(tabIdx);
			});
			headerLayout->addWidget(btn);
		}
		headerLayout->addStretch(1);

		auto edgeBtn = new QPushButton(u"Edge DevTools (F12)"_q, header);
		edgeBtn->setProperty("pill", true);
		edgeBtn->setCursor(Qt::PointingHandCursor);
		edgeBtn->setToolTip(u"Открыть полное окно Chromium/Edge DevTools"_q);
		QObject::connect(edgeBtn, &QPushButton::clicked, [=] {
			if (_callbacks.openNativeDevTools) {
				_callbacks.openNativeDevTools();
			}
		});
		headerLayout->addWidget(edgeBtn);

		auto clearBtn = new QPushButton(u"Очистить"_q, header);
		clearBtn->setProperty("pill", true);
		clearBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(clearBtn, &QPushButton::clicked, [=] {
			clearAll();
		});
		headerLayout->addWidget(clearBtn);

		auto closeBtn = new QPushButton(u"×"_q, header);
		closeBtn->setProperty("pill", true);
		closeBtn->setCursor(Qt::PointingHandCursor);
		closeBtn->setFixedWidth(30);
		closeBtn->setToolTip(u"Закрыть панель разработчика"_q);
		QObject::connect(closeBtn, &QPushButton::clicked, [=] {
			if (_callbacks.requestClose) {
				_callbacks.requestClose();
			}
		});
		headerLayout->addWidget(closeBtn);

		rootLayout->addWidget(header);

		_stack = new QStackedWidget(this);
		_stack->addWidget(buildNetworkTab());
		_stack->addWidget(buildFilesTab());
		_stack->addWidget(buildConsoleTab());
		_stack->addWidget(buildStorageTab());
		rootLayout->addWidget(_stack, 1);

		auto statusBar = new QWidget(this);
		statusBar->setObjectName(u"tgDevStatusBar"_q);
		auto statusLayout = new QHBoxLayout(statusBar);
		statusLayout->setContentsMargins(12, 5, 12, 5);
		statusLayout->setSpacing(12);
		_statusLeftLabel = new QLabel(u"Запросов: 0"_q, statusBar);
		_statusRightLabel = new QLabel(u"Ctrl+Shift+D · F12"_q, statusBar);
		_statusRightLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		_statusRightLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
		statusLayout->addWidget(_statusLeftLabel);
		statusLayout->addWidget(_statusRightLabel, 1);
		rootLayout->addWidget(statusBar);

		switchTab(0);
	}

	QWidget *buildNetworkTab() {
		auto page = new QWidget(this);
		auto layout = new QVBoxLayout(page);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);

		auto bar = new QWidget(page);
		bar->setObjectName(u"tgDevToolbar"_q);
		auto barLayout = new QVBoxLayout(bar);
		barLayout->setContentsMargins(10, 8, 10, 8);
		barLayout->setSpacing(7);

		auto searchRow = new QHBoxLayout();
		searchRow->setContentsMargins(0, 0, 0, 0);
		searchRow->setSpacing(6);

		_netFilterEdit = new QLineEdit(bar);
		_netFilterEdit->setPlaceholderText(u"Фильтр по пути, URL, методу, коду, MIME..."_q);
		_netFilterEdit->setClearButtonEnabled(true);
		QObject::connect(_netFilterEdit, &QLineEdit::textChanged, [=] {
			rebuildNetworkList();
		});
		searchRow->addWidget(_netFilterEdit, 1);

		_hideDataBtn = new QPushButton(u"Без data:"_q, bar);
		_hideDataBtn->setProperty("pill", true);
		_hideDataBtn->setCursor(Qt::PointingHandCursor);
		_hideDataBtn->setToolTip(u"Скрыть встроенные base64 data: URL из списка"_q);
		setButtonActive(_hideDataBtn, _hideDataUrls);
		QObject::connect(_hideDataBtn, &QPushButton::clicked, [=] {
			_hideDataUrls = !_hideDataUrls;
			setButtonActive(_hideDataBtn, _hideDataUrls);
			rebuildNetworkList();
		});
		searchRow->addWidget(_hideDataBtn);
		barLayout->addLayout(searchRow);

		auto pillsRow = new QHBoxLayout();
		pillsRow->setContentsMargins(0, 0, 0, 0);
		pillsRow->setSpacing(5);
		const std::vector<std::pair<QString, QString>> kinds = {
			{ u"all"_q, u"Все"_q },
			{ u"json"_q, u"API"_q },
			{ u"js"_q, u"JS"_q },
			{ u"css"_q, u"CSS"_q },
			{ u"html"_q, u"HTML"_q },
			{ u"img"_q, u"Медиа"_q },
			{ u"err"_q, u"Ошибки"_q },
		};
		for (const auto &[key, label] : kinds) {
			auto btn = new QPushButton(label, bar);
			btn->setProperty("pill", true);
			if (key == u"err"_q) {
				btn->setProperty("danger", true);
				_netErrFilterBtn = btn;
			}
			btn->setCursor(Qt::PointingHandCursor);
			const auto filterKey = key;
			QObject::connect(btn, &QPushButton::clicked, [=] {
				_netKindFilter = filterKey;
				for (const auto &[k, b] : _netFilterButtons) {
					setButtonActive(b, k == _netKindFilter);
				}
				rebuildNetworkList();
			});
			_netFilterButtons.push_back({ key, btn });
			setButtonActive(btn, key == u"all"_q);
			pillsRow->addWidget(btn);
		}
		pillsRow->addStretch(1);
		barLayout->addLayout(pillsRow);
		layout->addWidget(bar);

		_netSplitter = new QSplitter(Qt::Vertical, page);
		auto splitter = _netSplitter;

		_networkTree = new QTreeWidget(splitter);
		_networkTree->setRootIsDecorated(false);
		_networkTree->setAlternatingRowColors(true);
		_networkTree->setUniformRowHeights(true);
		_networkTree->setHeaderLabels({
			u"Метод"_q,
			u"Код"_q,
			u"Тип"_q,
			u"Размер"_q,
			u"Ресурс / URL"_q,
		});
		_networkTree->header()->setStretchLastSection(true);
		_networkTree->setColumnWidth(0, 68);
		_networkTree->setColumnWidth(1, 56);
		_networkTree->setColumnWidth(2, 62);
		_networkTree->setColumnWidth(3, 84);
		QObject::connect(
			_networkTree,
			&QTreeWidget::currentItemChanged,
			[=](QTreeWidgetItem *cur, QTreeWidgetItem *) {
				_selectedRequestId = cur
					? cur->data(0, Qt::UserRole).toULongLong()
					: 0;
				updateNetworkDetails();
			});
		splitter->addWidget(_networkTree);

		auto detailsWrap = new QWidget(splitter);
		auto detailsLayout = new QVBoxLayout(detailsWrap);
		detailsLayout->setContentsMargins(0, 0, 0, 0);
		detailsLayout->setSpacing(0);

		_netSummaryBar = new QWidget(detailsWrap);
		_netSummaryBar->setObjectName(u"tgDevSummaryBar"_q);
		auto sumLayout = new QHBoxLayout(_netSummaryBar);
		sumLayout->setContentsMargins(10, 7, 10, 7);
		sumLayout->setSpacing(8);
		_netMethodBadge = new QLabel(u"GET"_q, _netSummaryBar);
		_netMethodBadge->setObjectName(u"tgDevBadge"_q);
		_netStatusBadge = new QLabel(u"200"_q, _netSummaryBar);
		_netStatusBadge->setObjectName(u"tgDevBadge"_q);
		_netUrlTitle = new QLabel(u"Выберите запрос"_q, _netSummaryBar);
		_netUrlTitle->setObjectName(u"tgDevTitle"_q);
		_netUrlTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		_netUrlTitle->setMinimumWidth(60);
		_netMetaLabel = new QLabel(QString(), _netSummaryBar);
		sumLayout->addWidget(_netMethodBadge);
		sumLayout->addWidget(_netStatusBadge);
		sumLayout->addWidget(_netUrlTitle, 1);
		sumLayout->addWidget(_netMetaLabel);
		_netSummaryBar->hide();
		detailsLayout->addWidget(_netSummaryBar);

		auto detBar = new QWidget(detailsWrap);
		detBar->setObjectName(u"tgDevToolbar"_q);
		auto detBarLayout = new QHBoxLayout(detBar);
		detBarLayout->setContentsMargins(10, 6, 10, 6);
		detBarLayout->setSpacing(5);

		_netSubRespBtn = new QPushButton(u"Ответ"_q, detBar);
		_netSubHeadersBtn = new QPushButton(u"Заголовки"_q, detBar);
		_netSubReqBtn = new QPushButton(u"Запрос"_q, detBar);
		const std::array<QPushButton*, 3> subBtns = {
			_netSubRespBtn,
			_netSubHeadersBtn,
			_netSubReqBtn,
		};
		for (auto i = 0; i < 3; ++i) {
			subBtns[i]->setProperty("pill", true);
			subBtns[i]->setCursor(Qt::PointingHandCursor);
			QObject::connect(subBtns[i], &QPushButton::clicked, [=] {
				_netDetailsTab = i;
				updateNetDetailsTabButtons();
				updateNetworkDetails();
			});
			detBarLayout->addWidget(subBtns[i]);
		}
		updateNetDetailsTabButtons();

		detBarLayout->addStretch(1);

		auto replayBtn = new QPushButton(u"Повтор"_q, detBar);
		replayBtn->setProperty("pill", true);
		replayBtn->setCursor(Qt::PointingHandCursor);
		replayBtn->setToolTip(u"Повторить выбранный запрос через fetch() в WebApp"_q);
		QObject::connect(replayBtn, &QPushButton::clicked, [=] {
			replaySelectedRequest();
		});
		detBarLayout->addWidget(replayBtn);

		auto copyUrlBtn = new QPushButton(u"URL"_q, detBar);
		copyUrlBtn->setProperty("pill", true);
		copyUrlBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyUrlBtn, &QPushButton::clicked, [=] {
			if (const auto req = findSelectedRequest()) {
				QGuiApplication::clipboard()->setText(req->url);
				notify(u"URL скопирован"_q);
			}
		});
		detBarLayout->addWidget(copyUrlBtn);

		auto copyCurlBtn = new QPushButton(u"cURL"_q, detBar);
		copyCurlBtn->setProperty("pill", true);
		copyCurlBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyCurlBtn, &QPushButton::clicked, [=] {
			if (const auto req = findSelectedRequest()) {
				QGuiApplication::clipboard()->setText(buildCurlCommand(*req));
				notify(u"cURL скопирован"_q);
			}
		});
		detBarLayout->addWidget(copyCurlBtn);

		auto copyBodyBtn = new QPushButton(u"Копировать"_q, detBar);
		copyBodyBtn->setProperty("pill", true);
		copyBodyBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyBodyBtn, &QPushButton::clicked, [=] {
			QGuiApplication::clipboard()->setText(_netDetailsEdit->toPlainText());
			notify(u"Содержимое скопировано"_q);
		});
		detBarLayout->addWidget(copyBodyBtn);

		auto saveBodyBtn = new QPushButton(u"Сохранить"_q, detBar);
		saveBodyBtn->setProperty("pill", true);
		saveBodyBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(saveBodyBtn, &QPushButton::clicked, [=] {
			if (const auto req = findSelectedRequest()) {
				const auto raw = !req->responseBody.isEmpty()
					? req->responseBody
					: DecodeDataUrlPayload(req->url);
				saveBytesToFile(
					raw.isEmpty() ? _netDetailsEdit->toPlainText().toUtf8() : raw,
					suggestedNameFromUrl(req->url, req->kind, req->mimeType));
			}
		});
		detBarLayout->addWidget(saveBodyBtn);

		detailsLayout->addWidget(detBar);

		auto findRow = new QWidget(detailsWrap);
		findRow->setObjectName(u"tgDevToolbar"_q);
		auto findLayout = new QHBoxLayout(findRow);
		findLayout->setContentsMargins(10, 5, 10, 5);
		findLayout->setSpacing(6);
		_netFindEdit = new QLineEdit(findRow);
		_netFindEdit->setPlaceholderText(u"Поиск в тексте ответа..."_q);
		_netFindEdit->setClearButtonEnabled(true);
		QObject::connect(_netFindEdit, &QLineEdit::textChanged, [=](const QString &q) {
			const auto [cur, tot] = _netDetailsEdit->setSearchQuery(q, true);
			updateMatchBadge(_netFindCountLabel, cur, tot);
		});
		QObject::connect(_netFindEdit, &QLineEdit::returnPressed, [=] {
			const auto [cur, tot] = _netDetailsEdit->stepSearch(false);
			updateMatchBadge(_netFindCountLabel, cur, tot);
		});
		findLayout->addWidget(_netFindEdit, 1);

		_netFindCountLabel = new QLabel(findRow);
		_netFindCountLabel->setObjectName(u"tgDevMatchCount"_q);
		_netFindCountLabel->hide();
		findLayout->addWidget(_netFindCountLabel);

		auto prevBtn = new QPushButton(u"▲"_q, findRow);
		prevBtn->setProperty("pill", true);
		prevBtn->setFixedWidth(30);
		prevBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(prevBtn, &QPushButton::clicked, [=] {
			const auto [cur, tot] = _netDetailsEdit->stepSearch(true);
			updateMatchBadge(_netFindCountLabel, cur, tot);
		});
		findLayout->addWidget(prevBtn);

		auto nextBtn = new QPushButton(u"▼"_q, findRow);
		nextBtn->setProperty("pill", true);
		nextBtn->setFixedWidth(30);
		nextBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(nextBtn, &QPushButton::clicked, [=] {
			const auto [cur, tot] = _netDetailsEdit->stepSearch(false);
			updateMatchBadge(_netFindCountLabel, cur, tot);
		});
		findLayout->addWidget(nextBtn);

		_netWrapBtn = new QPushButton(u"Перенос"_q, findRow);
		_netWrapBtn->setProperty("pill", true);
		_netWrapBtn->setCursor(Qt::PointingHandCursor);
		setButtonActive(_netWrapBtn, _netWordWrap);
		QObject::connect(_netWrapBtn, &QPushButton::clicked, [=] {
			_netWordWrap = !_netWordWrap;
			setButtonActive(_netWrapBtn, _netWordWrap);
			_netDetailsEdit->setLineWrapMode(_netWordWrap
				? QPlainTextEdit::WidgetWidth
				: QPlainTextEdit::NoWrap);
		});
		findLayout->addWidget(_netWrapBtn);

		_netPrettyBtn = new QPushButton(u"Формат"_q, findRow);
		_netPrettyBtn->setProperty("pill", true);
		_netPrettyBtn->setCursor(Qt::PointingHandCursor);
		setButtonActive(_netPrettyBtn, _netPretty);
		QObject::connect(_netPrettyBtn, &QPushButton::clicked, [=] {
			_netPretty = !_netPretty;
			setButtonActive(_netPrettyBtn, _netPretty);
			updateNetworkDetails();
		});
		findLayout->addWidget(_netPrettyBtn);
		detailsLayout->addWidget(findRow);

		_netDetailsEdit = new CodeEditor(detailsWrap, true);
		_netDetailsEdit->setFont(MonospaceFont());
		_netDetailsEdit->setLineWrapMode(_netWordWrap
			? QPlainTextEdit::WidgetWidth
			: QPlainTextEdit::NoWrap);
		_netDetailsEdit->setContentText(u"Выберите запрос в списке слева"_q, DevHighlightMode::Plain);
		detailsLayout->addWidget(_netDetailsEdit, 1);

		_netImageCanvas = new CheckerImageCanvas(detailsWrap);
		_netImageCanvas->hide();
		detailsLayout->addWidget(_netImageCanvas, 1);

		splitter->addWidget(detailsWrap);
		splitter->setSizes({ 360, 440 });
		layout->addWidget(splitter, 1);
		return page;
	}

	QWidget *buildFilesTab() {
		auto page = new QWidget(this);
		auto layout = new QVBoxLayout(page);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);

		auto bar = new QWidget(page);
		bar->setObjectName(u"tgDevToolbar"_q);
		auto barLayout = new QHBoxLayout(bar);
		barLayout->setContentsMargins(10, 8, 10, 8);
		barLayout->setSpacing(6);

		_fileFilterEdit = new QLineEdit(bar);
		_fileFilterEdit->setPlaceholderText(u"Поиск файла (.js, .css, .html, .json)..."_q);
		_fileFilterEdit->setClearButtonEnabled(true);
		QObject::connect(_fileFilterEdit, &QLineEdit::textChanged, [=] {
			rebuildFilesTree();
		});
		barLayout->addWidget(_fileFilterEdit, 1);

		auto domBtn = new QPushButton(u"Снимок DOM"_q, bar);
		domBtn->setProperty("pill", true);
		domBtn->setCursor(Qt::PointingHandCursor);
		domBtn->setToolTip(u"Прочитать текущий живой HTML-код страницы"_q);
		QObject::connect(domBtn, &QPushButton::clicked, [=] {
			if (_callbacks.evalJs) {
				_callbacks.evalJs(SnapshotDomScript());
			}
		});
		barLayout->addWidget(domBtn);

		auto saveAllBtn = new QPushButton(u"Выгрузить всё"_q, bar);
		saveAllBtn->setProperty("pill", true);
		saveAllBtn->setCursor(Qt::PointingHandCursor);
		saveAllBtn->setToolTip(u"Сохранить все загруженные ресурсы в папку"_q);
		QObject::connect(saveAllBtn, &QPushButton::clicked, [=] {
			exportAllFiles();
		});
		barLayout->addWidget(saveAllBtn);

		layout->addWidget(bar);

		_filesSplitter = new QSplitter(Qt::Vertical, page);
		auto splitter = _filesSplitter;

		_filesTree = new QTreeWidget(splitter);
		_filesTree->setAlternatingRowColors(true);
		_filesTree->setHeaderLabels({ u"Файл / Ресурс"_q, u"Тип"_q, u"Размер"_q });
		_filesTree->header()->setStretchLastSection(false);
		_filesTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
		_filesTree->setColumnWidth(1, 62);
		_filesTree->setColumnWidth(2, 80);
		QObject::connect(
			_filesTree,
			&QTreeWidget::currentItemChanged,
			[=](QTreeWidgetItem *cur, QTreeWidgetItem *) {
				const auto key = cur
					? cur->data(0, Qt::UserRole).toString()
					: QString();
				if (!key.isEmpty()) {
					_selectedFileKey = key;
					updateFileViewer();
				}
			});
		splitter->addWidget(_filesTree);

		auto viewerWrap = new QWidget(splitter);
		auto viewerLayout = new QVBoxLayout(viewerWrap);
		viewerLayout->setContentsMargins(0, 0, 0, 0);
		viewerLayout->setSpacing(0);

		auto infoBar = new QWidget(viewerWrap);
		infoBar->setObjectName(u"tgDevSummaryBar"_q);
		auto infoLayout = new QHBoxLayout(infoBar);
		infoLayout->setContentsMargins(10, 6, 10, 6);
		infoLayout->setSpacing(6);

		_fileInfoLabel = new QLabel(u"Выберите файл для чтения"_q, infoBar);
		_fileInfoLabel->setObjectName(u"tgDevTitle"_q);
		_fileInfoLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		_fileInfoLabel->setMinimumWidth(60);
		infoLayout->addWidget(_fileInfoLabel, 1);

		auto copyBtn = new QPushButton(u"Копировать"_q, infoBar);
		copyBtn->setProperty("pill", true);
		copyBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyBtn, &QPushButton::clicked, [=] {
			QGuiApplication::clipboard()->setText(_fileViewerEdit->toPlainText());
			notify(u"Файл скопирован"_q);
		});
		infoLayout->addWidget(copyBtn);

		auto saveBtn = new QPushButton(u"Сохранить"_q, infoBar);
		saveBtn->setProperty("pill", true);
		saveBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(saveBtn, &QPushButton::clicked, [=] {
			if (const auto it = _files.find(_selectedFileKey)
				; it != _files.end()) {
				saveBytesToFile(it->second.data, SuggestedFileName(it->second));
			}
		});
		infoLayout->addWidget(saveBtn);
		viewerLayout->addWidget(infoBar);

		auto findBar = new QWidget(viewerWrap);
		findBar->setObjectName(u"tgDevToolbar"_q);
		auto findLayout = new QHBoxLayout(findBar);
		findLayout->setContentsMargins(10, 5, 10, 5);
		findLayout->setSpacing(6);

		_fileFindEdit = new QLineEdit(findBar);
		_fileFindEdit->setPlaceholderText(u"Поиск внутри файла..."_q);
		_fileFindEdit->setClearButtonEnabled(true);
		QObject::connect(_fileFindEdit, &QLineEdit::textChanged, [=](const QString &q) {
			const auto [cur, tot] = _fileViewerEdit->setSearchQuery(q, true);
			updateMatchBadge(_fileFindCountLabel, cur, tot);
		});
		QObject::connect(_fileFindEdit, &QLineEdit::returnPressed, [=] {
			const auto [cur, tot] = _fileViewerEdit->stepSearch(false);
			updateMatchBadge(_fileFindCountLabel, cur, tot);
		});
		findLayout->addWidget(_fileFindEdit, 1);

		_fileFindCountLabel = new QLabel(findBar);
		_fileFindCountLabel->setObjectName(u"tgDevMatchCount"_q);
		_fileFindCountLabel->hide();
		findLayout->addWidget(_fileFindCountLabel);

		auto fPrev = new QPushButton(u"▲"_q, findBar);
		fPrev->setProperty("pill", true);
		fPrev->setFixedWidth(30);
		fPrev->setCursor(Qt::PointingHandCursor);
		QObject::connect(fPrev, &QPushButton::clicked, [=] {
			const auto [cur, tot] = _fileViewerEdit->stepSearch(true);
			updateMatchBadge(_fileFindCountLabel, cur, tot);
		});
		findLayout->addWidget(fPrev);

		auto fNext = new QPushButton(u"▼"_q, findBar);
		fNext->setProperty("pill", true);
		fNext->setFixedWidth(30);
		fNext->setCursor(Qt::PointingHandCursor);
		QObject::connect(fNext, &QPushButton::clicked, [=] {
			const auto [cur, tot] = _fileViewerEdit->stepSearch(false);
			updateMatchBadge(_fileFindCountLabel, cur, tot);
		});
		findLayout->addWidget(fNext);

		_fileWrapBtn = new QPushButton(u"Перенос"_q, findBar);
		_fileWrapBtn->setProperty("pill", true);
		_fileWrapBtn->setCursor(Qt::PointingHandCursor);
		setButtonActive(_fileWrapBtn, _fileWordWrap);
		QObject::connect(_fileWrapBtn, &QPushButton::clicked, [=] {
			_fileWordWrap = !_fileWordWrap;
			setButtonActive(_fileWrapBtn, _fileWordWrap);
			_fileViewerEdit->setLineWrapMode(_fileWordWrap
				? QPlainTextEdit::WidgetWidth
				: QPlainTextEdit::NoWrap);
		});
		findLayout->addWidget(_fileWrapBtn);

		_filePrettyBtn = new QPushButton(u"Формат"_q, findBar);
		_filePrettyBtn->setProperty("pill", true);
		_filePrettyBtn->setCursor(Qt::PointingHandCursor);
		setButtonActive(_filePrettyBtn, _filePretty);
		QObject::connect(_filePrettyBtn, &QPushButton::clicked, [=] {
			_filePretty = !_filePretty;
			setButtonActive(_filePrettyBtn, _filePretty);
			updateFileViewer();
		});
		findLayout->addWidget(_filePrettyBtn);
		viewerLayout->addWidget(findBar);

		_fileViewerEdit = new CodeEditor(viewerWrap, true);
		_fileViewerEdit->setFont(MonospaceFont());
		_fileViewerEdit->setLineWrapMode(_fileWordWrap
			? QPlainTextEdit::WidgetWidth
			: QPlainTextEdit::NoWrap);
		_fileViewerEdit->setContentText(u"Выберите файл в списке слева"_q, DevHighlightMode::Plain);
		viewerLayout->addWidget(_fileViewerEdit, 1);

		_fileImageCanvas = new CheckerImageCanvas(viewerWrap);
		_fileImageCanvas->hide();
		viewerLayout->addWidget(_fileImageCanvas, 1);

		splitter->addWidget(viewerWrap);
		splitter->setSizes({ 340, 460 });
		layout->addWidget(splitter, 1);
		return page;
	}

	QWidget *buildConsoleTab() {
		auto page = new QWidget(this);
		auto layout = new QVBoxLayout(page);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);

		auto bar = new QWidget(page);
		bar->setObjectName(u"tgDevToolbar"_q);
		auto barLayout = new QHBoxLayout(bar);
		barLayout->setContentsMargins(10, 8, 10, 8);
		barLayout->setSpacing(6);

		_consoleFilterEdit = new QLineEdit(bar);
		_consoleFilterEdit->setPlaceholderText(u"Фильтр логов консоли..."_q);
		_consoleFilterEdit->setClearButtonEnabled(true);
		QObject::connect(_consoleFilterEdit, &QLineEdit::textChanged, [=] {
			rebuildConsoleView();
		});
		barLayout->addWidget(_consoleFilterEdit, 1);

		const std::vector<std::pair<QString, QString>> levels = {
			{ u"all"_q, u"Все"_q },
			{ u"log"_q, u"Логи"_q },
			{ u"warn"_q, u"Предупр."_q },
			{ u"error"_q, u"Ошибки"_q },
		};
		for (const auto &[key, label] : levels) {
			auto btn = new QPushButton(label, bar);
			btn->setProperty("pill", true);
			if (key == u"error"_q) {
				btn->setProperty("danger", true);
			}
			btn->setCursor(Qt::PointingHandCursor);
			const auto lvl = key;
			QObject::connect(btn, &QPushButton::clicked, [=] {
				_consoleLevelFilter = lvl;
				for (const auto &[k, b] : _consoleLevelButtons) {
					setButtonActive(b, k == _consoleLevelFilter);
				}
				rebuildConsoleView();
			});
			_consoleLevelButtons.push_back({ key, btn });
			setButtonActive(btn, key == u"all"_q);
			barLayout->addWidget(btn);
		}

		auto copyBtn = new QPushButton(u"Копировать"_q, bar);
		copyBtn->setProperty("pill", true);
		copyBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyBtn, &QPushButton::clicked, [=] {
			QGuiApplication::clipboard()->setText(_consoleView->toPlainText());
			notify(u"Логи консоли скопированы"_q);
		});
		barLayout->addWidget(copyBtn);
		layout->addWidget(bar);

		_consoleView = new CodeEditor(page, false);
		_consoleView->setFont(MonospaceFont());
		_consoleView->setLineWrapMode(QPlainTextEdit::WidgetWidth);
		_consoleView->setHighlightMode(DevHighlightMode::Console);
		layout->addWidget(_consoleView, 1);

		auto inputBar = new QWidget(page);
		inputBar->setObjectName(u"tgDevToolbar"_q);
		auto inputLayout = new QHBoxLayout(inputBar);
		inputLayout->setContentsMargins(10, 8, 10, 8);
		inputLayout->setSpacing(6);

		_consoleInput = new HistoryLineEdit(inputBar);
		_consoleInput->setFont(MonospaceFont());
		_consoleInput->setPlaceholderText(u"> Выполнить JavaScript в WebApp (Enter, ↑/↓ история)..."_q);
		QObject::connect(_consoleInput, &QLineEdit::returnPressed, [=] {
			executeConsoleInput();
		});
		inputLayout->addWidget(_consoleInput, 1);

		auto runBtn = new QPushButton(u"Выполнить"_q, inputBar);
		runBtn->setProperty("accent", true);
		runBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(runBtn, &QPushButton::clicked, [=] {
			executeConsoleInput();
		});
		inputLayout->addWidget(runBtn);
		layout->addWidget(inputBar);
		return page;
	}

	QWidget *buildStorageTab() {
		auto page = new QWidget(this);
		auto layout = new QVBoxLayout(page);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);

		auto bar = new QWidget(page);
		bar->setObjectName(u"tgDevToolbar"_q);
		auto barLayout = new QHBoxLayout(bar);
		barLayout->setContentsMargins(10, 8, 10, 8);
		barLayout->setSpacing(6);

		auto refreshBtn = new QPushButton(u"Обновить"_q, bar);
		refreshBtn->setProperty("accent", true);
		refreshBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(refreshBtn, &QPushButton::clicked, [=] {
			requestStorageRefresh();
		});
		barLayout->addWidget(refreshBtn);

		auto copyUrlBtn = new QPushButton(u"URL"_q, bar);
		copyUrlBtn->setProperty("pill", true);
		copyUrlBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyUrlBtn, &QPushButton::clicked, [=] {
			if (!_currentUrl.isEmpty()) {
				QGuiApplication::clipboard()->setText(_currentUrl);
				notify(u"URL скопирован"_q);
			}
		});
		barLayout->addWidget(copyUrlBtn);

		auto copyInitBtn = new QPushButton(u"initData"_q, bar);
		copyInitBtn->setProperty("pill", true);
		copyInitBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyInitBtn, &QPushButton::clicked, [=] {
			if (!_lastInitData.isEmpty()) {
				QGuiApplication::clipboard()->setText(_lastInitData);
				notify(u"Telegram initData скопирован"_q);
			} else {
				notify(u"initData пуст — нажмите Обновить"_q);
			}
		});
		barLayout->addWidget(copyInitBtn);

		auto copyJsonBtn = new QPushButton(u"JSON"_q, bar);
		copyJsonBtn->setProperty("pill", true);
		copyJsonBtn->setCursor(Qt::PointingHandCursor);
		QObject::connect(copyJsonBtn, &QPushButton::clicked, [=] {
			QGuiApplication::clipboard()->setText(QString::fromUtf8(
				QJsonDocument(_lastStorageJson).toJson(QJsonDocument::Indented)));
			notify(u"Снимок данных скопирован"_q);
		});
		barLayout->addWidget(copyJsonBtn);
		barLayout->addStretch(1);

		_storageFindEdit = new QLineEdit(bar);
		_storageFindEdit->setPlaceholderText(u"Поиск в данных..."_q);
		_storageFindEdit->setClearButtonEnabled(true);
		_storageFindEdit->setMaximumWidth(240);
		QObject::connect(_storageFindEdit, &QLineEdit::textChanged, [=](const QString &q) {
			_storageView->setSearchQuery(q, true);
		});
		QObject::connect(_storageFindEdit, &QLineEdit::returnPressed, [=] {
			_storageView->stepSearch(false);
		});
		barLayout->addWidget(_storageFindEdit);
		layout->addWidget(bar);

		_storageView = new CodeEditor(page, true);
		_storageView->setFont(MonospaceFont());
		_storageView->setLineWrapMode(QPlainTextEdit::WidgetWidth);
		_storageView->setContentText(
			u"Нажмите «Обновить» для чтения URL, Telegram.WebApp.initData, localStorage, sessionStorage и cookies."_q,
			DevHighlightMode::Headers);
		layout->addWidget(_storageView, 1);
		return page;
	}

	void switchTab(int index) {
		_currentTab = index;
		_stack->setCurrentIndex(index);
		setButtonActive(_tabNetBtn, index == 0);
		setButtonActive(_tabFilesBtn, index == 1);
		setButtonActive(_tabConsoleBtn, index == 2);
		setButtonActive(_tabStorageBtn, index == 3);
		if (index == 1 && _filesDirty) {
			rebuildFilesTree();
		} else if (index == 3) {
			requestStorageRefresh();
		}
	}

	void updateTabCounts() {
		_tabNetBtn->setText(_requests.empty()
			? u"Запросы"_q
			: u"Запросы (%1)"_q.arg(_requests.size()));
		_tabFilesBtn->setText(_files.empty()
			? u"Файлы"_q
			: u"Файлы (%1)"_q.arg(_files.size()));
		_tabConsoleBtn->setText(_consoleEntries.empty()
			? u"Консоль"_q
			: u"Консоль (%1)"_q.arg(_consoleEntries.size()));
		if (_netErrFilterBtn) {
			auto errCount = 0;
			for (const auto &r : _requests) {
				if (r.statusCode >= 400 || r.statusCode == 0) {
					++errCount;
				}
			}
			_netErrFilterBtn->setText(errCount > 0
				? u"Ошибки (%1)"_q.arg(errCount)
				: u"Ошибки"_q);
		}
	}

	void updateStatusBar() {
		if (!_statusLeftLabel || !_statusRightLabel) {
			return;
		}
		qint64 totalBytes = 0;
		auto errCount = 0;
		for (const auto &r : _requests) {
			totalBytes += (r.responseSize > 0 ? r.responseSize : r.responseBody.size());
			if (r.statusCode >= 400 || r.statusCode == 0) {
				++errCount;
			}
		}
		const auto shown = _networkTree ? _networkTree->topLevelItemCount() : 0;
		auto left = u"Запросов: %1"_q.arg(_requests.size());
		if (shown != int(_requests.size())) {
			left += u" (показано %1)"_q.arg(shown);
		}
		left += u"  ·  Передано: %1  ·  Файлов: %2"_q
			.arg(FormatBytes(totalBytes))
			.arg(_files.size());
		if (errCount > 0) {
			left += u"  ·  Ошибок: %1"_q.arg(errCount);
		}
		_statusLeftLabel->setText(left);

		const auto parsed = QUrl(_currentUrl);
		const auto host = parsed.host().isEmpty() ? u"Ctrl+Shift+D · F12"_q : parsed.host() + u"  ·  Ctrl+Shift+D"_q;
		_statusRightLabel->setText(host);
		_statusRightLabel->setToolTip(_currentUrl);
	}

	void updateNetDetailsTabButtons() {
		setButtonActive(_netSubRespBtn, _netDetailsTab == 0);
		setButtonActive(_netSubHeadersBtn, _netDetailsTab == 1);
		setButtonActive(_netSubReqBtn, _netDetailsTab == 2);
	}

	void updateNetSummaryBanner(const RequestEntry *req) {
		if (!_netSummaryBar) {
			return;
		}
		if (!req) {
			_netSummaryBar->hide();
			return;
		}
		const auto mColor = ColorForMethod(req->method, _isDarkTheme);
		const auto sColor = ColorForStatus(req->statusCode, _isDarkTheme);
		const auto badgeStyle = [](QColor c) {
			return u"background: rgba(%1,%2,%3,36); color: %4; border: 1px solid rgba(%1,%2,%3,96); border-radius: 5px; padding: 2px 7px; font-size: 11.5px; font-weight: 700;"_q
				.arg(c.red())
				.arg(c.green())
				.arg(c.blue())
				.arg(c.name(QColor::HexRgb));
		};
		_netMethodBadge->setText(req->method);
		_netMethodBadge->setStyleSheet(badgeStyle(mColor));
		const auto statusLabel = (req->statusCode > 0)
			? (req->statusText.isEmpty()
				? QString::number(req->statusCode)
				: u"%1 %2"_q.arg(req->statusCode).arg(req->statusText))
			: u"ERR"_q;
		_netStatusBadge->setText(statusLabel);
		_netStatusBadge->setStyleSheet(badgeStyle(sColor));

		const auto disp = FormatDisplayUrl(req->url);
		_netUrlTitle->setText(disp.left(120));
		_netUrlTitle->setToolTip(req->url);
		const auto bytes = req->responseSize > 0 ? req->responseSize : req->responseBody.size();
		_netMetaLabel->setText(u"%1  ·  %2  ·  %3"_q
			.arg(FormatBytes(bytes))
			.arg(req->kind)
			.arg(req->timestamp));
		_netSummaryBar->show();
	}

	[[nodiscard]] bool matchesNetworkFilter(const RequestEntry &entry) const {
		if (_hideDataUrls && entry.url.startsWith(u"data:"_q, Qt::CaseInsensitive)) {
			return false;
		}
		if (_netKindFilter == u"err"_q) {
			if (entry.statusCode < 400 && entry.statusCode != 0) {
				return false;
			}
		} else if (_netKindFilter == u"img"_q) {
			if (entry.kind != u"img"_q && entry.kind != u"media"_q && entry.kind != u"font"_q) {
				return false;
			}
		} else if (_netKindFilter != u"all"_q) {
			if (entry.kind != _netKindFilter) {
				return false;
			}
		}
		const auto q = _netFilterEdit ? _netFilterEdit->text().trimmed() : QString();
		if (q.isEmpty()) {
			return true;
		}
		return entry.url.contains(q, Qt::CaseInsensitive)
			|| entry.method.contains(q, Qt::CaseInsensitive)
			|| entry.mimeType.contains(q, Qt::CaseInsensitive)
			|| QString::number(entry.statusCode).contains(q);
	}

	QTreeWidgetItem *makeNetworkItem(const RequestEntry &entry) const {
		auto item = new QTreeWidgetItem({
			entry.method,
			entry.statusCode > 0 ? QString::number(entry.statusCode) : u"—"_q,
			entry.kind,
			FormatBytes(entry.responseSize > 0
				? entry.responseSize
				: entry.responseBody.size()),
			FormatDisplayUrl(entry.url),
		});
		item->setData(0, Qt::UserRole, qulonglong(entry.id));
		item->setSizeHint(0, QSize(0, 28));
		item->setToolTip(4, entry.url);
		item->setTextAlignment(1, Qt::AlignCenter);
		item->setTextAlignment(2, Qt::AlignCenter);
		item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);

		auto boldFont = item->font(0);
		boldFont.setBold(true);
		item->setFont(0, boldFont);
		item->setFont(1, boldFont);
		item->setForeground(0, ColorForMethod(entry.method, _isDarkTheme));
		item->setForeground(1, ColorForStatus(entry.statusCode, _isDarkTheme));
		item->setForeground(2, ColorForKind(entry.kind, _isDarkTheme));
		return item;
	}

	void appendOrRefreshNetworkList(const RequestEntry &entry) {
		if (!matchesNetworkFilter(entry)) {
			return;
		}
		_networkTree->addTopLevelItem(makeNetworkItem(entry));
		while (_networkTree->topLevelItemCount() > int(kMaxRequests)) {
			delete _networkTree->takeTopLevelItem(0);
		}
	}

	void rebuildNetworkList() {
		const auto selected = _selectedRequestId;
		_networkTree->clear();
		QTreeWidgetItem *restore = nullptr;
		for (const auto &entry : _requests) {
			if (!matchesNetworkFilter(entry)) {
				continue;
			}
			const auto item = makeNetworkItem(entry);
			_networkTree->addTopLevelItem(item);
			if (entry.id == selected) {
				restore = item;
			}
		}
		if (restore) {
			_networkTree->setCurrentItem(restore);
		}
		updateStatusBar();
	}

	[[nodiscard]] const RequestEntry *findSelectedRequest() const {
		for (const auto &entry : _requests) {
			if (entry.id == _selectedRequestId) {
				return &entry;
			}
		}
		return nullptr;
	}

	void replaySelectedRequest() {
		const auto req = findSelectedRequest();
		if (!req || !_callbacks.evalJs) {
			return;
		}
		if (req->url.startsWith(u"data:"_q, Qt::CaseInsensitive)) {
			notify(u"Нельзя повторить встроенный data: URL"_q);
			return;
		}
		auto opts = QJsonObject();
		opts.insert(u"method"_q, req->method);
		opts.insert(u"credentials"_q, u"include"_q);
		if (!req->requestBody.isEmpty() && req->method != u"GET"_q && req->method != u"HEAD"_q) {
			opts.insert(u"body"_q, req->requestBody);
		}
		const auto payload = QJsonDocument(QJsonArray{ req->url, opts }).toJson(QJsonDocument::Compact);
		const auto script = QByteArray("(function(){const a=") + payload
			+ QByteArray(";fetch(a[0],a[1]).catch(function(e){console.error('Replay error:',e);});})();");
		_callbacks.evalJs(script);
		notify(u"Запрос отправлен повторно: %1"_q.arg(req->method));
	}

	void updateNetworkDetails() {
		const auto req = findSelectedRequest();
		updateNetSummaryBanner(req);
		if (!req) {
			_netImageCanvas->hide();
			_netDetailsEdit->show();
			_netDetailsEdit->setContentText(u"Выберите запрос в списке слева"_q, DevHighlightMode::Plain);
			updateMatchBadge(_netFindCountLabel, 0, 0);
			return;
		}
		if (_netDetailsTab == 0) {
			if (IsImagePayload(req->mimeType, req->kind)) {
				const auto bytes = !req->responseBody.isEmpty()
					? req->responseBody
					: DecodeDataUrlPayload(req->url);
				auto img = QImage();
				if (!bytes.isEmpty() && img.loadFromData(bytes)) {
					_netImageCanvas->setImage(
						img,
						u"%1 × %2 px  ·  %3  ·  %4"_q
							.arg(img.width())
							.arg(img.height())
							.arg(req->mimeType.isEmpty() ? u"image"_q : req->mimeType)
							.arg(FormatBytes(bytes.size())));
					_netDetailsEdit->hide();
					_netImageCanvas->show();
					return;
				}
			}
			_netImageCanvas->hide();
			_netDetailsEdit->show();
			if (!req->responseBodyLoaded) {
				_netDetailsEdit->setContentText(
					u"Тело ответа не захвачено (статус %1, тип %2, размер %3)."_q
						.arg(req->statusCode)
						.arg(req->mimeType.isEmpty() ? u"—"_q : req->mimeType)
						.arg(FormatBytes(req->responseSize)),
					DevHighlightMode::Plain);
			} else {
				_netDetailsEdit->setContentText(
					FormatBodyForView(
						req->responseBody,
						req->mimeType,
						req->kind,
						req->responseBodyTruncated,
						_netPretty),
					ModeForKind(req->kind, req->mimeType));
			}
		} else if (_netDetailsTab == 1) {
			_netImageCanvas->hide();
			_netDetailsEdit->show();
			auto lines = QStringList();
			lines.push_back(u"=== ОБЩЕЕ ==="_q);
			lines.push_back(u"URL: %1"_q.arg(req->url));
			lines.push_back(u"Метод: %1"_q.arg(req->method));
			lines.push_back(u"Статус: %1 %2"_q.arg(req->statusCode).arg(req->statusText));
			lines.push_back(u"Время: %1"_q.arg(req->timestamp));
			lines.push_back(u"MIME: %1"_q.arg(req->mimeType.isEmpty() ? u"—"_q : req->mimeType));
			lines.push_back(u"Размер: %1"_q.arg(FormatBytes(req->responseSize > 0
				? req->responseSize
				: req->responseBody.size())));
			const auto parsed = QUrl(req->url);
			if (parsed.hasQuery()) {
				const auto items = QUrlQuery(parsed).queryItems(QUrl::FullyDecoded);
				if (!items.isEmpty()) {
					lines.push_back(QString());
					lines.push_back(u"=== QUERY-ПАРАМЕТРЫ ==="_q);
					for (const auto &[k, v] : items) {
						lines.push_back(u"%1: %2"_q.arg(k, v));
					}
				}
			}
			lines.push_back(QString());
			lines.push_back(u"=== ЗАГОЛОВКИ ОТВЕТА (%1) ==="_q.arg(req->responseHeaders.size()));
			for (const auto &[k, v] : req->responseHeaders) {
				lines.push_back(u"%1: %2"_q.arg(k, v));
			}
			lines.push_back(QString());
			lines.push_back(u"=== ЗАГОЛОВКИ ЗАПРОСА (%1) ==="_q.arg(req->requestHeaders.size()));
			for (const auto &[k, v] : req->requestHeaders) {
				lines.push_back(u"%1: %2"_q.arg(k, v));
			}
			_netDetailsEdit->setContentText(lines.join(u'\n'), DevHighlightMode::Headers);
		} else {
			_netImageCanvas->hide();
			_netDetailsEdit->show();
			if (req->requestBody.isEmpty()) {
				const auto parsed = QUrl(req->url);
				if (parsed.hasQuery()) {
					auto lines = QStringList();
					lines.push_back(u"=== QUERY-ПАРАМЕТРЫ ==="_q);
					for (const auto &[k, v] : QUrlQuery(parsed).queryItems(QUrl::FullyDecoded)) {
						lines.push_back(u"%1: %2"_q.arg(k, v));
					}
					_netDetailsEdit->setContentText(lines.join(u'\n'), DevHighlightMode::Headers);
				} else {
					_netDetailsEdit->setContentText(u"(тело запроса отсутствует)"_q, DevHighlightMode::Plain);
				}
			} else {
				auto err = QJsonParseError();
				const auto doc = QJsonDocument::fromJson(req->requestBody.toUtf8(), &err);
				if (err.error == QJsonParseError::NoError && !doc.isNull()) {
					_netDetailsEdit->setContentText(
						QString::fromUtf8(doc.toJson(_netPretty
							? QJsonDocument::Indented
							: QJsonDocument::Compact)),
						DevHighlightMode::Json);
				} else {
					_netDetailsEdit->setContentText(req->requestBody, DevHighlightMode::Plain);
				}
			}
		}
		if (_netFindEdit && !_netFindEdit->text().isEmpty()) {
			const auto [cur, tot] = _netDetailsEdit->setSearchQuery(_netFindEdit->text(), false);
			updateMatchBadge(_netFindCountLabel, cur, tot);
		} else {
			updateMatchBadge(_netFindCountLabel, 0, 0);
		}
	}

	[[nodiscard]] QString buildCurlCommand(const RequestEntry &req) const {
		const auto esc = [](QString s) {
			s.replace(u"'"_q, u"'\\''"_q);
			return u"'"_q + s + u"'"_q;
		};
		auto parts = QStringList();
		parts.push_back(u"curl -X %1 %2"_q.arg(req.method, esc(req.url)));
		for (const auto &[k, v] : req.requestHeaders) {
			parts.push_back(u"  -H %1"_q.arg(esc(k + u": "_q + v)));
		}
		if (!req.requestBody.isEmpty()) {
			parts.push_back(u"  --data-raw %1"_q.arg(esc(req.requestBody)));
		}
		return parts.join(u" \\\n"_q);
	}

	void upsertFileFromRequest(const RequestEntry &entry) {
		if (entry.url.startsWith(u"data:"_q, Qt::CaseInsensitive)) {
			const auto idx = ++_dataUrlCounter;
			const auto ext = entry.mimeType.contains(u"png"_q)
				? u"png"_q
				: entry.mimeType.contains(u"webp"_q)
				? u"webp"_q
				: entry.mimeType.contains(u"gif"_q)
				? u"gif"_q
				: entry.mimeType.contains(u"svg"_q)
				? u"svg"_q
				: u"jpg"_q;
			const auto key = u"data://embedded_%1.%2"_q.arg(idx).arg(ext);
			auto file = FileEntry{
				.key = key,
				.host = u"Встроенные (data:)"_q,
				.displayPath = u"embedded_%1.%2"_q.arg(idx).arg(ext),
				.url = entry.url,
				.mimeType = entry.mimeType,
				.kind = entry.kind,
				.data = entry.responseBody,
				.truncated = entry.responseBodyTruncated,
			};
			_files[key] = std::move(file);
			_filesDirty = true;
			return;
		}
		const auto parsed = QUrl(entry.url);
		if (!parsed.isValid()) {
			return;
		}
		const auto host = parsed.host().isEmpty()
			? u"(local)"_q
			: parsed.host();
		auto path = parsed.path();
		if (path.isEmpty() || path == u"/"_q) {
			path = (entry.kind == u"html"_q)
				? u"/index.html"_q
				: u"/index"_q;
		}
		if (parsed.hasQuery()) {
			path += u"?"_q + parsed.query().left(64);
		}
		const auto key = host + path;
		auto file = FileEntry{
			.key = key,
			.host = host,
			.displayPath = path,
			.url = entry.url,
			.mimeType = entry.mimeType,
			.kind = entry.kind,
			.data = entry.responseBody,
			.truncated = entry.responseBodyTruncated,
		};
		_files[key] = std::move(file);
		_filesDirty = true;
	}

	void rebuildFilesTree() {
		_filesDirty = false;
		const auto filter = _fileFilterEdit
			? _fileFilterEdit->text().trimmed()
			: QString();
		const auto prevSelected = _selectedFileKey;
		_filesTree->clear();

		auto groups = std::map<QString, std::vector<const FileEntry*>>();
		for (const auto &[key, file] : _files) {
			if (!filter.isEmpty()
				&& !file.displayPath.contains(filter, Qt::CaseInsensitive)
				&& !file.host.contains(filter, Qt::CaseInsensitive)
				&& !file.kind.contains(filter, Qt::CaseInsensitive)
				&& !file.mimeType.contains(filter, Qt::CaseInsensitive)) {
				continue;
			}
			groups[file.host].push_back(&file);
		}

		QTreeWidgetItem *toSelect = nullptr;
		for (auto &[host, entries] : groups) {
			std::sort(entries.begin(), entries.end(), [](const FileEntry *a, const FileEntry *b) {
				return a->displayPath < b->displayPath;
			});
			auto hostItem = new QTreeWidgetItem({
				u"%1 (%2)"_q.arg(host).arg(entries.size()),
				QString(),
				QString(),
			});
			auto groupFont = hostItem->font(0);
			groupFont.setBold(true);
			hostItem->setFont(0, groupFont);
			hostItem->setSizeHint(0, QSize(0, 28));
			_filesTree->addTopLevelItem(hostItem);
			for (const auto *file : entries) {
				auto child = new QTreeWidgetItem({
					file->displayPath,
					file->kind,
					FormatBytes(file->data.size()),
				});
				child->setData(0, Qt::UserRole, file->key);
				child->setSizeHint(0, QSize(0, 26));
				child->setToolTip(0, file->url);
				child->setTextAlignment(1, Qt::AlignCenter);
				child->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
				child->setForeground(1, ColorForKind(file->kind, _isDarkTheme));
				hostItem->addChild(child);
				if (file->key == prevSelected) {
					toSelect = child;
				}
			}
			hostItem->setExpanded(true);
		}
		if (toSelect) {
			_filesTree->setCurrentItem(toSelect);
		}
	}

	void selectFileByKey(const QString &key) {
		for (auto i = 0; i < _filesTree->topLevelItemCount(); ++i) {
			const auto hostItem = _filesTree->topLevelItem(i);
			for (auto j = 0; j < hostItem->childCount(); ++j) {
				const auto child = hostItem->child(j);
				if (child->data(0, Qt::UserRole).toString() == key) {
					_filesTree->setCurrentItem(child);
					return;
				}
			}
		}
	}

	void updateFileViewer() {
		const auto it = _files.find(_selectedFileKey);
		if (it == _files.end()) {
			_fileImageCanvas->hide();
			_fileViewerEdit->show();
			_fileViewerEdit->setContentText(u"Выберите файл в списке слева"_q, DevHighlightMode::Plain);
			_fileInfoLabel->setText(u"Выберите файл для чтения"_q);
			updateMatchBadge(_fileFindCountLabel, 0, 0);
			return;
		}
		const auto &file = it->second;
		_fileInfoLabel->setText(u"%1  ·  %2  ·  %3"_q
			.arg(file.displayPath)
			.arg(file.mimeType.isEmpty() ? file.kind : file.mimeType)
			.arg(FormatBytes(file.data.size())));
		_fileInfoLabel->setToolTip(file.url);

		if (IsImagePayload(file.mimeType, file.kind) && !file.data.isEmpty()) {
			auto img = QImage();
			if (img.loadFromData(file.data)) {
				_fileImageCanvas->setImage(
					img,
					u"%1 × %2 px  ·  %3  ·  %4"_q
						.arg(img.width())
						.arg(img.height())
						.arg(file.mimeType.isEmpty() ? u"image"_q : file.mimeType)
						.arg(FormatBytes(file.data.size())));
				_fileViewerEdit->hide();
				_fileImageCanvas->show();
				return;
			}
		}
		_fileImageCanvas->hide();
		_fileViewerEdit->show();
		_fileViewerEdit->setContentText(
			FormatBodyForView(
				file.data,
				file.mimeType,
				file.kind,
				file.truncated,
				_filePretty),
			ModeForKind(file.kind, file.mimeType));
		if (_fileFindEdit && !_fileFindEdit->text().isEmpty()) {
			const auto [cur, tot] = _fileViewerEdit->setSearchQuery(_fileFindEdit->text(), false);
			updateMatchBadge(_fileFindCountLabel, cur, tot);
		} else {
			updateMatchBadge(_fileFindCountLabel, 0, 0);
		}
	}

	void rebuildConsoleView() {
		const auto filter = _consoleFilterEdit
			? _consoleFilterEdit->text().trimmed()
			: QString();
		auto lines = QStringList();
		for (const auto &entry : _consoleEntries) {
			if (_consoleLevelFilter == u"error"_q && entry.level != u"error"_q) {
				continue;
			} else if (_consoleLevelFilter == u"warn"_q && entry.level != u"warn"_q) {
				continue;
			} else if (_consoleLevelFilter == u"log"_q
				&& (entry.level == u"error"_q || entry.level == u"warn"_q)) {
				continue;
			}
			if (!filter.isEmpty()
				&& !entry.text.contains(filter, Qt::CaseInsensitive)
				&& !entry.level.contains(filter, Qt::CaseInsensitive)) {
				continue;
			}
			const auto tag = (entry.level == u"error"_q)
				? u"ERR"_q
				: (entry.level == u"warn"_q)
				? u"WRN"_q
				: (entry.level == u"input"_q)
				? u"JS>"_q
				: (entry.level == u"result"_q)
				? u" <="_q
				: u"LOG"_q;
			lines.push_back(u"[%1] [%2] %3"_q.arg(
				entry.timestamp,
				tag,
				entry.text));
		}
		_consoleView->setContentText(lines.join(u'\n'), DevHighlightMode::Console);
		auto cursor = _consoleView->textCursor();
		cursor.movePosition(QTextCursor::End);
		_consoleView->setTextCursor(cursor);
	}

	void executeConsoleInput() {
		const auto code = _consoleInput->text().trimmed();
		if (code.isEmpty()) {
			return;
		}
		_consoleInput->pushHistory(code);
		_consoleInput->clear();
		addConsoleMessage(u"input"_q, code);
		if (_callbacks.evalJs) {
			_callbacks.evalJs(WrapEvalScript(code));
		}
	}

	void renderStorageView() {
		auto lines = QStringList();
		lines.push_back(u"=== СТРАНИЦА ==="_q);
		lines.push_back(u"URL: %1"_q.arg(_lastStorageJson.value(u"url"_q).toString(_currentUrl)));
		lines.push_back(u"Title: %1"_q.arg(_lastStorageJson.value(u"title"_q).toString()));
		lines.push_back(QString());

		lines.push_back(u"=== TELEGRAM WEBAPP ==="_q);
		const auto tg = _lastStorageJson.value(u"tg"_q);
		if (tg.isObject()) {
			const auto obj = tg.toObject();
			lines.push_back(u"Version: %1 | Platform: %2 | Scheme: %3"_q
				.arg(obj.value(u"version"_q).toString())
				.arg(obj.value(u"platform"_q).toString())
				.arg(obj.value(u"colorScheme"_q).toString()));
			lines.push_back(u"initData: %1"_q.arg(obj.value(u"initData"_q).toString()));
			lines.push_back(u"initDataUnsafe:"_q);
			lines.push_back(QString::fromUtf8(
				QJsonDocument(obj.value(u"initDataUnsafe"_q).toObject())
					.toJson(QJsonDocument::Indented)));
		} else {
			lines.push_back(u"(Telegram.WebApp не найден на странице)"_q);
		}
		lines.push_back(QString());

		lines.push_back(u"=== LOCAL STORAGE ==="_q);
		const auto ls = _lastStorageJson.value(u"localStorage"_q).toObject();
		if (ls.isEmpty()) {
			lines.push_back(u"(пусто)"_q);
		} else {
			for (auto it = ls.begin(); it != ls.end(); ++it) {
				lines.push_back(u"%1 = %2"_q.arg(it.key(), it.value().toString()));
			}
		}
		lines.push_back(QString());

		lines.push_back(u"=== SESSION STORAGE ==="_q);
		const auto ss = _lastStorageJson.value(u"sessionStorage"_q).toObject();
		if (ss.isEmpty()) {
			lines.push_back(u"(пусто)"_q);
		} else {
			for (auto it = ss.begin(); it != ss.end(); ++it) {
				lines.push_back(u"%1 = %2"_q.arg(it.key(), it.value().toString()));
			}
		}
		lines.push_back(QString());

		lines.push_back(u"=== COOKIES ==="_q);
		const auto cookies = _lastStorageJson.value(u"cookie"_q).toString();
		lines.push_back(cookies.isEmpty() ? u"(пусто или HttpOnly)"_q : cookies);

		_storageView->setContentText(lines.join(u'\n'), DevHighlightMode::Headers);
	}

	[[nodiscard]] QString suggestedNameFromUrl(
			const QString &url,
			const QString &kind,
			const QString &mime) const {
		auto tmp = FileEntry();
		tmp.url = url;
		tmp.kind = kind;
		tmp.mimeType = mime;
		return SuggestedFileName(tmp);
	}

	void saveBytesToFile(const QByteArray &data, const QString &defaultName) {
		const auto path = QFileDialog::getSaveFileName(
			window(),
			u"Сохранить файл"_q,
			defaultName);
		if (path.isEmpty()) {
			return;
		}
		auto file = QFile(path);
		if (file.open(QIODevice::WriteOnly)) {
			file.write(data);
			file.close();
			notify(u"Сохранено: %1"_q.arg(QFileInfo(path).fileName()));
		} else {
			notify(u"Не удалось сохранить файл"_q);
		}
	}

	void exportAllFiles() {
		if (_files.empty()) {
			notify(u"Нет загруженных файлов"_q);
			return;
		}
		const auto dirPath = QFileDialog::getExistingDirectory(
			window(),
			u"Выберите папку для выгрузки файлов WebApp"_q);
		if (dirPath.isEmpty()) {
			return;
		}
		auto saved = 0;
		for (const auto &[key, entry] : _files) {
			const auto hostDir = SanitizePathSegment(entry.host);
			const auto parsed = QUrl(entry.url);
			auto segments = entry.url.startsWith(u"data:"_q, Qt::CaseInsensitive)
				? QStringList{ SanitizePathSegment(entry.displayPath) }
				: parsed.path().split(u'/', Qt::SkipEmptyParts);
			for (auto &seg : segments) {
				seg = SanitizePathSegment(seg);
			}
			if (segments.isEmpty()) {
				segments.push_back(SuggestedFileName(entry));
			}
			const auto fileName = segments.takeLast();
			auto relDir = hostDir;
			if (!segments.isEmpty()) {
				relDir += u'/' + segments.join(u'/');
			}
			auto fullDir = QDir(dirPath);
			fullDir.mkpath(relDir);
			auto outPath = fullDir.filePath(relDir + u'/' + fileName);
			auto outFile = QFile(outPath);
			if (outFile.open(QIODevice::WriteOnly)) {
				outFile.write(entry.data);
				outFile.close();
				++saved;
			}
		}
		notify(u"Выгружено файлов: %1"_q.arg(saved));
	}

	void notify(const QString &text) {
		if (_callbacks.showToast) {
			_callbacks.showToast(text);
		}
	}

	Callbacks _callbacks;
	QObject *_focusFilter = nullptr;
	bool _isDarkTheme = true;
	QColor _accentColor = QColor(0x3b, 0x82, 0xf6);
	int _currentTab = 0;
	int _netDetailsTab = 0;
	bool _filesDirty = false;
	bool _netWordWrap = true;
	bool _netPretty = true;
	bool _fileWordWrap = true;
	bool _filePretty = true;
	bool _hideDataUrls = false;
	int _dataUrlCounter = 0;
	uint64 _nextRequestId = 0;
	uint64 _selectedRequestId = 0;
	QString _selectedFileKey;
	QString _netKindFilter = u"all"_q;
	QString _consoleLevelFilter = u"all"_q;
	QString _currentUrl;
	QString _lastInitData;
	QJsonObject _lastStorageJson;

	std::deque<RequestEntry> _requests;
	std::map<QString, FileEntry> _files;
	std::map<QString, QString> _pendingRequestBodies;
	std::deque<ConsoleEntry> _consoleEntries;

	QPushButton *_tabNetBtn = nullptr;
	QPushButton *_tabFilesBtn = nullptr;
	QPushButton *_tabConsoleBtn = nullptr;
	QPushButton *_tabStorageBtn = nullptr;
	QStackedWidget *_stack = nullptr;
	QLabel *_statusLeftLabel = nullptr;
	QLabel *_statusRightLabel = nullptr;

	QLineEdit *_netFilterEdit = nullptr;
	QPushButton *_hideDataBtn = nullptr;
	QPushButton *_netErrFilterBtn = nullptr;
	std::vector<std::pair<QString, QPushButton*>> _netFilterButtons;
	QSplitter *_netSplitter = nullptr;
	QTreeWidget *_networkTree = nullptr;
	QWidget *_netSummaryBar = nullptr;
	QLabel *_netMethodBadge = nullptr;
	QLabel *_netStatusBadge = nullptr;
	QLabel *_netUrlTitle = nullptr;
	QLabel *_netMetaLabel = nullptr;
	QPushButton *_netSubRespBtn = nullptr;
	QPushButton *_netSubHeadersBtn = nullptr;
	QPushButton *_netSubReqBtn = nullptr;
	QPushButton *_netWrapBtn = nullptr;
	QPushButton *_netPrettyBtn = nullptr;
	QLineEdit *_netFindEdit = nullptr;
	QLabel *_netFindCountLabel = nullptr;
	CodeEditor *_netDetailsEdit = nullptr;
	CheckerImageCanvas *_netImageCanvas = nullptr;

	QLineEdit *_fileFilterEdit = nullptr;
	QSplitter *_filesSplitter = nullptr;
	QTreeWidget *_filesTree = nullptr;
	QLabel *_fileInfoLabel = nullptr;
	QLineEdit *_fileFindEdit = nullptr;
	QLabel *_fileFindCountLabel = nullptr;
	QPushButton *_fileWrapBtn = nullptr;
	QPushButton *_filePrettyBtn = nullptr;
	CodeEditor *_fileViewerEdit = nullptr;
	CheckerImageCanvas *_fileImageCanvas = nullptr;

	QLineEdit *_consoleFilterEdit = nullptr;
	std::vector<std::pair<QString, QPushButton*>> _consoleLevelButtons;
	CodeEditor *_consoleView = nullptr;
	HistoryLineEdit *_consoleInput = nullptr;

	QLineEdit *_storageFindEdit = nullptr;
	CodeEditor *_storageView = nullptr;
};

}
