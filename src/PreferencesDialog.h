#pragma once

#include "Settings.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QFontComboBox;
class QSpinBox;

class PreferencesDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PreferencesDialog(const Settings::Values &current, QWidget *parent = nullptr);
    Settings::Values values() const;

private:
    void setValues(const Settings::Values &v);

    QComboBox *m_theme = nullptr;
    QCheckBox *m_systemFont = nullptr;
    QFontComboBox *m_font = nullptr;
    QSpinBox *m_fontSize = nullptr;
    QSpinBox *m_previewSize = nullptr;
    QComboBox *m_view = nullptr;
    QCheckBox *m_wrap = nullptr;
    QSpinBox *m_tab = nullptr;
    QSpinBox *m_width = nullptr;
    QCheckBox *m_title = nullptr;
    QCheckBox *m_autosave = nullptr;
    QSpinBox *m_seconds = nullptr;
    QCheckBox *m_reopen = nullptr;
    QCheckBox *m_numbers = nullptr;
};
