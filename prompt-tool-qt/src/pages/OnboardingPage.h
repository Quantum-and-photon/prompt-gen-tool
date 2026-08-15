#pragma once
#include <QWidget>
#include <QStackedWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>

class OnboardingPage : public QWidget
{
    Q_OBJECT
public:
    explicit OnboardingPage(QWidget* parent = nullptr);

signals:
    void completed();
    void skipped();

private slots:
    void onNext();
    void onPrevious();
    void onTestConnection();
    void onProviderChanged(int index);
    void onFinish();
    void onSkip();

private:
    void buildUI();
    void updateStepIndicator();
    void setStep(int step);

    QStackedWidget* m_stack = nullptr;
    QProgressBar*   m_progress = nullptr;
    QLabel*         m_stepLabel = nullptr;
    QPushButton*    m_prevBtn = nullptr;
    QPushButton*    m_nextBtn = nullptr;

    // Step 2 controls
    QComboBox*      m_providerCombo = nullptr;
    QLabel*         m_providerDescLabel = nullptr;

    // Step 3 controls
    QLineEdit*      m_apiKeyEdit = nullptr;
    QLineEdit*      m_baseUrlEdit = nullptr;
    QPushButton*    m_testBtn = nullptr;
    QLabel*         m_testResultLabel = nullptr;
    bool            m_connectionTested = false;

    int m_currentStep = 0;
    static const int TOTAL_STEPS = 4;
};
