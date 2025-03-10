#include "DidiCompensate/PeakFinder.h"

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

void PeakFinder::diff (std::vector<float> input, std::vector<float>& output) {
  output = std::vector<float> (input.size() - 1);

  for (size_t i = 1; i < input.size(); ++i)
    output[i - 1] = input[i] - input[i - 1];
}

void PeakFinder::vectorElementsProduct (std::vector<float> a, std::vector<float> b, std::vector<float>& product) {
  product = std::vector<float> (a.size());

  for (size_t i = 0; i < a.size(); ++i)
    product[i] = a[i] * b[i];
}

void PeakFinder::findIndicesLessThan (std::vector<float> input, float threshold, std::vector<int>& indices) {
  for (size_t i = 0; i < input.size(); ++i)
    if (input[i] < threshold)
      indices.push_back (static_cast<int> (i + 1));
}

void PeakFinder::selectElementsFromIndices (std::vector<float> input, std::vector<int> indices, std::vector<float>& output) {
  for (size_t i = 0; i < indices.size(); ++i)
    output.push_back (input[static_cast<size_t> (indices[i])]);
}

void PeakFinder::selectElementsFromIndices (std::vector<int> input, std::vector<int> indices, std::vector<int>& output) {
  for (size_t i = 0; i < indices.size(); ++i)
    output.push_back (input[static_cast<size_t> (indices[i])]);
}

void PeakFinder::signVector (std::vector<float> input, std::vector<int>& output) {
  output = std::vector<int> (input.size());

  for (size_t i = 0; i < input.size(); ++i) {
    if (input[i] > 0)
      output[i] = 1;
    else if (input[i] < 0)
      output[i] = -1;
    else
      output[i] = 0;
  }
}

void PeakFinder::scalarProduct (float scalar, std::vector<float> input, std::vector<float>& output) {
  output = std::vector<float> (input.size());

  for (size_t i = 0; i < input.size(); ++i)
    output[i] = scalar * input[i];
}

void PeakFinder::findPeaks (std::vector<float> x0, std::vector<int>& peakIndices, bool includeEndpoints, float extremaType) {
  auto minIdx = distance (x0.begin(), min_element (x0.begin(), x0.end()));
  auto maxIdx = distance (x0.begin(), max_element (x0.begin(), x0.end()));

  float sel = (x0[static_cast<size_t> (maxIdx)] - x0[static_cast<size_t> (minIdx)]) / 4.0f;
  int len0 = static_cast<int> (x0.size());

  scalarProduct (extremaType, x0, x0);

  std::vector<float> dx;
  this->diff (x0, dx);
  replace (dx.begin(), dx.end(), 0.0f, -PeakFinder::EPS);
  std::vector<float> dx0 (dx.begin(), dx.end() - 1);
  std::vector<float> dx0_1 (dx.begin() + 1, dx.end());
  std::vector<float> dx0_2;

  vectorElementsProduct (dx0, dx0_1, dx0_2);

  std::vector<int> ind;
  findIndicesLessThan (dx0_2, 0, ind); // Find where the derivative changes sign
  std::vector<float> x;
  float leftMin = 0.0f;
  int minMagIdx = 0;
  float minMag = 0.0f;

  if (includeEndpoints) {
    selectElementsFromIndices (x0, ind, x);
    x.insert (x.begin(), x0[0]);
    x.insert (x.end(), x0[x0.size() - 1]);
    ind.insert (ind.begin(), 1);
    ind.insert (ind.end(), len0);
    minMagIdx = static_cast<int> (distance (x.begin(), std::min_element (x.begin(), x.end())));
    minMag = x[static_cast<size_t> (minMagIdx)];
    leftMin = minMag;
  } else {
    selectElementsFromIndices (x0, ind, x);
    if (x.size() > 2) {
      minMagIdx = static_cast<int> (distance (x.begin(), std::min_element (x.begin(), x.end())));
      minMag = x[static_cast<size_t> (minMagIdx)];
      leftMin = x[0] < x0[0] ? x[0] : x0[0];
    }
  }

  int len = static_cast<int> (x.size());

  if (len > 2) {
    float tempMag = minMag;
    bool foundPeak = false;
    int ii;

    if (includeEndpoints) {
      // Deal with first point a little differently since tacked it on
      // Calculate the sign of the derivative since we tacked the first
      //  point on it does not neccessarily alternate like the rest.
      std::vector<float> xSub0 (x.begin(), x.begin() + 3);
      std::vector<float> xDiff;
      this->diff (xSub0, xDiff);

      std::vector<int> signDx;
      signVector (xDiff, signDx);

      if (signDx[0] <= 0) // The first point is larger or equal to the second
      {
        if (signDx[0] == signDx[1]) // Want alternating signs
        {
          x.erase (x.begin() + 1);
          ind.erase (ind.begin() + 1);
          len = len - 1;
        }
      } else // First point is smaller than the second
      {
        if (signDx[0] == signDx[1]) // Want alternating signs
        {
          x.erase (x.begin());
          ind.erase (ind.begin());
          len = len - 1;
        }
      }
    }

    //Skip the first point if it is smaller so we always start on maxima
    if (x[0] >= x[1])
      ii = 0;
    else
      ii = 1;

    //Preallocate max number of maxima
    float maxPeaks = static_cast<float> (ceilf (static_cast<float> (len) / 2.0f));
    std::vector<int> peakLoc(static_cast<size_t> (maxPeaks), 0);
    std::vector<float> peakMag(static_cast<std::vector<float>::size_type>(std::ceil(len / 2.0f)), 0.0);
    int cInd = 1;
    int tempLoc = 0;

    while (ii < len) {
      ii = ii + 1; //This is a peak
      //Reset peak finding if we had a peak and the next peak is bigger
      //than the last or the left min was small enough to reset.
      if (foundPeak) {
        tempMag = minMag;
        foundPeak = false;
      }

      //Found new peak that was lager than temp mag and selectivity larger
      //than the minimum to its left.

      if (x[static_cast<size_t> (ii - 1)] > tempMag && x[static_cast<size_t> (ii - 1)] > leftMin + sel) {
        tempLoc = ii - 1;
        tempMag = x[static_cast<size_t> (ii - 1)];
      }

      //Make sure we don't iterate past the length of our vector
      if (ii == len)
        break; //We assign the last point differently out of the loop

      ii = ii + 1; // Move onto the valley

      //Come down at least sel from peak
      if (! foundPeak && tempMag > sel + x[static_cast<size_t> (ii - 1)]) {
        foundPeak = true; //We have found a peak
        leftMin = x[static_cast<size_t> (ii - 1)];
        peakLoc[static_cast<size_t> (cInd - 1)] = tempLoc; // Add peak to index
        peakMag[static_cast<size_t> (cInd - 1)] = tempMag;
        cInd = cInd + 1;
      } else if (x[static_cast<size_t> (ii - 1)] < leftMin) // New left minima
        leftMin = x[static_cast<size_t> (ii - 1)];
    }

    // Check end point
    if (includeEndpoints) {
      if (x[static_cast<size_t> (x.size() - 1)] > tempMag && x[static_cast<size_t> (x.size() - 1)] > leftMin + sel) {
        peakLoc[static_cast<size_t> (cInd - 1)] = len - 1;
        peakMag[static_cast<size_t> (cInd - 1)] = x[static_cast<size_t> (x.size() - 1)];
        cInd = cInd + 1;
      } else if (! foundPeak && tempMag > minMag) // Check if we still need to add the last point
      {
        peakLoc[static_cast<size_t> (cInd - 1)] = tempLoc;
        peakMag[static_cast<size_t> (cInd - 1)] = tempMag;
        cInd = cInd + 1;
      }
    } else if (! foundPeak) {
      float minAux = x0[static_cast<size_t> (x0.size() - 1)] < x[x.size() - 1] ? x0[static_cast<size_t> (x0.size() - 1)] : x[static_cast<size_t> (x.size() - 1)];
      if (static_cast<size_t> (x[static_cast<size_t> (x.size() - 1)]) > tempMag && x[static_cast<size_t> (x.size() - 1)] > leftMin + sel) {
        peakLoc[static_cast<size_t> (cInd - 1)] = len - 1;
        peakMag[static_cast<size_t> (cInd - 1)] = x[static_cast<size_t> (x.size() - 1)];
        cInd = cInd + 1;
      } else if (! (tempMag > minAux + sel)) // Check if we still need to add the last point
      {
        peakLoc[static_cast<size_t> (cInd - 1)] = tempLoc;
        peakMag[static_cast<size_t> (cInd - 1)] = tempMag;
        cInd = cInd + 1;
      }
    }

    //Create output
    if (cInd > 0) {
      std::vector<int> peakLocTmp (peakLoc.begin(), peakLoc.begin() + cInd - 1);
      selectElementsFromIndices (ind, peakLocTmp, peakIndices);
    }
  }
}
