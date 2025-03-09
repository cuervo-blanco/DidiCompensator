#pragma once

#include "RingBuffer.h"
#include "Settings.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <juce_audio_devices/juce_audio_devices.h>

class Settings;

class InputLevelMeter : public juce::Component {
  public:
  InputLevelMeter();

  ~InputLevelMeter() override;

  void paint (juce::Graphics& g) override;
  void setLevel (float lev);
  void draw();

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InputLevelMeter)
  float level { 0 };
  Settings* inputLevelMeterSettings;
};

class ConfigSummary : public juce::Component {
  public:
  ConfigSummary();
  ~ConfigSummary() override;

  void paint (juce::Graphics& g) override;
  void resized() override;

  void initialize(Settings* newSettings);
  void setCPUUsage (float usage);
  void setLevel (float newLevel);

  void generateSummary();

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfigSummary)

  InputLevelMeter levelMeter;

  juce::Label cpuUsageText;
  juce::Label inputDeviceLabel;
  juce::Label outputDeviceLabel;
  juce::Label sampleRateLabel;
  juce::Label bufferSizeLabel;

  float level;

  Settings* configSettings;
};

class SourceConfig : public juce::Component {
  public:
  SourceConfig();
  ~SourceConfig() override;

  void paint (juce::Graphics& g) override;
  void resized() override;
  void initialize(Settings* newSettings);
  void sendConfiguration(juce::ComboBox* comboBox);
  void populate();
  void repopulate();
  void updateSelection();

  private:
  void flipBit (juce::BigInteger& channels, int index, int minNumber, int maxNumber);

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SourceConfig)

  juce::ComboBox numVirtualSources, numRealFront, numRealSide, numRealBack, spacingRealSources, frontAntennaSpacing, sideAntennaSpacing, backAntennaSpacing;
  Settings* sourceConfigSettings;
};

class DSPConfig : public juce::Component {
  public:
  DSPConfig();
  ~DSPConfig() override;
  void paint (juce::Graphics& g) override;
  void resized() override;
  void initialize(Settings* newSettings);
  void sendConfiguration(juce::ComboBox* comboBox);
  void populate();
  void repopulate();

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DSPConfig)

  juce::ComboBox inputDevice, outputDevice, sampleRate, bufferSize, numInputs, numOutputs;
  Settings* dspSettings;

  bool configured { false };
};

class Visualizer : public juce::Component {
  public:
  Visualizer();
  ~Visualizer() override;

  void paint (juce::Graphics&) override;
  void resized() override;

  void configureVisualizer(Settings* newSettings);
  void logFrameData(juce::Array<juce::Array<float>>* array, juce::String name);
  void logFrame(juce::Array<float>* array, juce::String name);
  void updateVirtualSourceVisualizer();
  void activateButtons();
  void deactivateButtons();
  void moveVirtualSource(int sourceIndex, float posX, float posY);
  void dspConfigRepopulate();
  void sourceConfigRepopulate();
  void setCPUUsageAndLevel (float cpu, float level);
  void generateSummary();

  private:
  void calculatePxToMeterRatio();
  void updateVirtualSourcePosition(int sourceIndex);
  void initializeVirtualSources();
  void updateSourceConfigSelection();

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Visualizer)

  bool confInicial { false };
  Settings* visualizerSettings;

  ConfigSummary configSummary;
  juce::TabbedComponent tabComponent;
  SourceConfig sourceConfig;
  DSPConfig dspConfig;
};
