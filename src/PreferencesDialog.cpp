#include "PreferencesDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

PreferencesDialog::PreferencesDialog(const Settings::Values &current, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Preferences"));
    setMinimumWidth(440);
    auto *root = new QVBoxLayout(this);

    // --- Appearance ---
    auto *appearance = new QGroupBox(tr("Appearance"));
    auto *af = new QFormLayout(appearance);
    m_theme = new QComboBox;
    m_theme->addItem(tr("Dark"), true);
    m_theme->addItem(tr("Light"), false);
    af->addRow(tr("Theme"), m_theme);

    m_systemFont = new QCheckBox(tr("Use the system monospace font"));
    m_font = new QFontComboBox;
    m_font->setFontFilters(QFontComboBox::MonospacedFonts);
    m_fontSize = new QSpinBox;
    m_fontSize->setRange(8, 32);
    m_fontSize->setSuffix(tr(" pt"));
    m_previewSize = new QSpinBox;
    m_previewSize->setRange(8, 32);
    m_previewSize->setSuffix(tr(" pt"));
    af->addRow(m_systemFont);
    af->addRow(tr("Editor font"), m_font);
    af->addRow(tr("Editor font size"), m_fontSize);
    af->addRow(tr("Preview font size"), m_previewSize);
    connect(m_systemFont, &QCheckBox::toggled, m_font, &QWidget::setDisabled);
    root->addWidget(appearance);

    // --- Editor ---
    auto *editor = new QGroupBox(tr("Editor"));
    auto *ef = new QFormLayout(editor);
    m_view = new QComboBox;
    m_view->addItem(tr("Editor only"), 1);
    m_view->addItem(tr("Editor and preview side by side"), 0);
    m_view->addItem(tr("Preview only"), 2);
    m_wrap = new QCheckBox(tr("Wrap long lines"));
    m_tab = new QSpinBox;
    m_tab->setRange(1, 8);
    m_tab->setSuffix(tr(" spaces"));
    ef->addRow(tr("Default layout for notes"), m_view);
    ef->addRow(m_wrap);
    ef->addRow(tr("Tab width"), m_tab);
    m_width = new QSpinBox;
    m_width->setRange(0, 2400);
    m_width->setSingleStep(20);
    m_width->setSpecialValueText(tr("Full width"));
    m_width->setSuffix(tr(" px"));
    m_title = new QCheckBox(tr("Show the note title above the text"));
    ef->addRow(tr("Text column width"), m_width);
    ef->addRow(m_title);
    root->addWidget(editor);

    // --- Saving ---
    auto *saving = new QGroupBox(tr("Saving"));
    auto *sf = new QFormLayout(saving);
    m_autosave = new QCheckBox(tr("Autosave notes"));
    m_seconds = new QSpinBox;
    m_seconds->setRange(1, 60);
    m_seconds->setSuffix(tr(" s after you stop typing"));
    sf->addRow(m_autosave);
    sf->addRow(tr("Autosave delay"), m_seconds);
    auto *hint = new QLabel(tr("With autosave off, QtNotes asks before you close a note with unsaved changes."));
    hint->setWordWrap(true);
    sf->addRow(hint);
    connect(m_autosave, &QCheckBox::toggled, m_seconds, &QWidget::setEnabled);
    root->addWidget(saving);

    // --- General ---
    auto *general = new QGroupBox(tr("General"));
    auto *gf = new QFormLayout(general);
    m_reopen = new QCheckBox(tr("Reopen the last vault when QtNotes starts"));
    m_numbers = new QCheckBox(tr("Show Ctrl+1…9 numbers next to items in the file tree"));
    gf->addRow(m_reopen);
    gf->addRow(m_numbers);
    root->addWidget(general);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel
                                         | QDialogButtonBox::RestoreDefaults);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked,
            this, [this] { setValues(Settings::Values()); });
    root->addWidget(buttons);

    setValues(current);
}

void PreferencesDialog::setValues(const Settings::Values &v)
{
    m_theme->setCurrentIndex(v.dark ? 0 : 1);
    m_systemFont->setChecked(v.editorFont.isEmpty());
    if (!v.editorFont.isEmpty())
        m_font->setCurrentFont(QFont(v.editorFont));
    m_font->setDisabled(v.editorFont.isEmpty());
    m_fontSize->setValue(v.editorFontSize);
    m_previewSize->setValue(v.previewFontSize);
    m_view->setCurrentIndex(qMax(0, m_view->findData(v.viewMode)));
    m_wrap->setChecked(v.wrap);
    m_tab->setValue(v.tabWidth);
    m_width->setValue(v.contentWidth);
    m_title->setChecked(v.showTitle);
    m_autosave->setChecked(v.autosave);
    m_seconds->setValue(v.autosaveSeconds);
    m_seconds->setEnabled(v.autosave);
    m_reopen->setChecked(v.reopenLastVault);
    m_numbers->setChecked(v.showNumbers);
}

Settings::Values PreferencesDialog::values() const
{
    Settings::Values v;
    v.dark = m_theme->currentData().toBool();
    v.editorFont = m_systemFont->isChecked() ? QString() : m_font->currentFont().family();
    v.editorFontSize = m_fontSize->value();
    v.previewFontSize = m_previewSize->value();
    v.viewMode = m_view->currentData().toInt();
    v.wrap = m_wrap->isChecked();
    v.tabWidth = m_tab->value();
    v.contentWidth = m_width->value();
    v.showTitle = m_title->isChecked();
    v.autosave = m_autosave->isChecked();
    v.autosaveSeconds = m_seconds->value();
    v.reopenLastVault = m_reopen->isChecked();
    v.showNumbers = m_numbers->isChecked();
    return v;
}
