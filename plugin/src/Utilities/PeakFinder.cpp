#include "DidiCompensate/Utilities/PeakFinder.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <vector>
#include <cmath>

PeakFinder::PeakFinder() {
}

PeakFinder::~PeakFinder() {
}

void PeakFinder::diff(std::vector<float> input, std::vector<float>& output) {
  output = std::vector<float>(input.size() - 1);

  for(size_t i = 1; i < input.size(); ++i)
    output[i - 1] = input[i] - input[i - 1];
}

void PeakFinder::product(std::vector<float> a, std::vector<float> b, std::vector<float>& product) {
  product = std::vector<float>(a.size());

  for(size_t i = 0; i < a.size(); ++i)
    product[i] = a[i] * b[i];
}

void PeakFinder::indicesLessThan(std::vector<float> input, float threshold, std::vector<int>& indices) {
  for(size_t i = 0; i < input.size(); ++i)
    if(input[i] < threshold)
      indices.push_back(static_cast<int>(i + 1));
}

template<typename T>
void PeakFinder::gather(std::vector<T>& input, std::vector<int>& indices, std::vector<T>& output) {
  for(size_t i = 0; i < indices.size(); ++i)
    output.push_back(input[static_cast<size_t>(indices[i])]);
}

void PeakFinder::sign(std::vector<float> input, std::vector<int>& output) {
  output = std::vector<int>(input.size());

  for(size_t i = 0; i < input.size(); ++i) {
    if(input[i] > 0)
      output[i] = 1;
    else if(input[i] < 0)
      output[i] = -1;
    else
      output[i] = 0;
  }
}

void PeakFinder::scalar(float scalar, std::vector<float> input, std::vector<float>& output) {
  output = std::vector<float>(input.size());

  for(size_t i = 0; i < input.size(); ++i)
    output[i] = scalar * input[i];
}

void PeakFinder::scaleSignal (std::vector<float>& signal, float extremaType)
{
    scalar (extremaType, signal, signal);
}

void PeakFinder::computeDerivative (const std::vector<float>& signal, std::vector<float>& derivative)
{
    diff (signal, derivative);
    std::replace (derivative.begin(), derivative.end(), 0.0f, -PeakFinder::EPS);
}

void PeakFinder::findSignChangeIndices (const std::vector<float>& derivative, std::vector<int>& signChangeIndices)
{
    std::vector<float> head (derivative.begin(), derivative.end() - 1);
    std::vector<float> tail (derivative.begin() + 1, derivative.end());

    std::vector<float> productVec;
    product (head, tail, productVec);

    indicesLessThan (productVec, 0.0f, signChangeIndices);
}

void PeakFinder::buildCandidateExtrema (const std::vector<float>& scaledSignal,
                                        const std::vector<int>& signChangeIndices,
                                        bool includeEndpoints,
                                        std::vector<float>& candidateMagnitudes,
                                        std::vector<int>& candidateIndices,
                                        float& leftMin)
{
    candidateMagnitudes.clear();
    candidateIndices = signChangeIndices; // copy indices
    gather (const_cast<std::vector<float>&>(scaledSignal), candidateIndices, candidateMagnitudes);

    if (includeEndpoints)
    {
        candidateMagnitudes.insert (candidateMagnitudes.begin(), scaledSignal.front());
        candidateMagnitudes.push_back (scaledSignal.back());

        candidateIndices.insert (candidateIndices.begin(), 0);
        candidateIndices.push_back (static_cast<int>(scaledSignal.size() - 1));
    }

    leftMin = candidateMagnitudes.empty() ? 0.0f
                                          : *std::min_element (candidateMagnitudes.begin(), candidateMagnitudes.end());
}

void PeakFinder::ensureAlternatingSigns (std::vector<float>& candidateMagnitudes,
                                         std::vector<int>& candidateIndices,
                                         bool includeEndpoints)
{
    if (!includeEndpoints || candidateMagnitudes.size() < 3) return;

    std::vector<float> firstThree (candidateMagnitudes.begin(), candidateMagnitudes.begin() + 3);
    std::vector<float> diffFirstThree;
    diff (firstThree, diffFirstThree);

    std::vector<int> signDiff;
    sign (diffFirstThree, signDiff);

    if (signDiff[0] <= 0)
    {
        if (signDiff[0] == signDiff[1])
        {
            candidateMagnitudes.erase (candidateMagnitudes.begin() + 1);
            candidateIndices.erase (candidateIndices.begin() + 1);
        }
    }
    else
    {
        if (signDiff[0] == signDiff[1])
        {
            candidateMagnitudes.erase (candidateMagnitudes.begin());
            candidateIndices.erase (candidateIndices.begin());
        }
    }
}

void PeakFinder::searchPeaks (const std::vector<float>& candidateMagnitudes,
                              float selectivity,
                              float initialLeftMin,
                              bool includeEndpoints,
                              std::vector<int>& peakLocations)
{
    peakLocations.clear();
    if (candidateMagnitudes.size() < 3) return;

    float leftMin   = initialLeftMin;
    float tempPeak  = 0.0f;
    int   tempLoc   = 0;
    bool  hasTemp   = false;
    bool  foundPeak = false;

    size_t i = (candidateMagnitudes[0] >= candidateMagnitudes[1]) ? 0 : 1; // start on a maximum

    while (i < candidateMagnitudes.size())
    {
        if (candidateMagnitudes[i] > tempPeak && candidateMagnitudes[i] > leftMin + selectivity)
        {
            tempPeak = candidateMagnitudes[i];
            tempLoc  = static_cast<int>(i);
            hasTemp  = true;
        }

        if (++i >= candidateMagnitudes.size()) break; // move to valley safely

        if (hasTemp && !foundPeak && tempPeak > candidateMagnitudes[i] + selectivity)
        {
            foundPeak = true;
            leftMin   = candidateMagnitudes[i];
            peakLocations.push_back (tempLoc);
        }
        else if (candidateMagnitudes[i] < leftMin)
        {
            leftMin = candidateMagnitudes[i];
        }

        ++i; // advance to next potential maximum
        if (foundPeak)
        {
            tempPeak  = 0.0f;
            hasTemp   = false;
            foundPeak = false;
        }
    }

    if (includeEndpoints && hasTemp)
        peakLocations.push_back (tempLoc);
}

void PeakFinder::findPeaks (const std::vector<float>& inputSignal,
                            std::vector<int>&          peakIndices,
                            bool                       includeEndpoints,
                            float                      extremaType)
{
    auto [minIter, maxIter] = std::minmax_element (inputSignal.begin(), inputSignal.end());
    const float selectivity = (*maxIter - *minIter) / 4.0f;

    std::vector<float> scaledSignal = inputSignal;
    scaleSignal (scaledSignal, extremaType);

    std::vector<float> derivative;
    computeDerivative (scaledSignal, derivative);

    std::vector<int> signChangeIndices;
    findSignChangeIndices (derivative, signChangeIndices);

    std::vector<float> candidateMagnitudes;
    std::vector<int>   candidateIndices;
    float              leftMin = 0.0f;
    buildCandidateExtrema (scaledSignal, signChangeIndices, includeEndpoints,
                           candidateMagnitudes, candidateIndices, leftMin);

    ensureAlternatingSigns (candidateMagnitudes, candidateIndices, includeEndpoints);

    std::vector<int> peakLocations;
    searchPeaks (candidateMagnitudes, selectivity, leftMin, includeEndpoints, peakLocations);

    peakIndices.clear();
    gather (candidateIndices, peakLocations, peakIndices);
}

