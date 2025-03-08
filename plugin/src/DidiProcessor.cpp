#include "DidiCompensate/DidiProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <vector>

//==============================================================================
PeakFinder::PeakFinder() {
  // In your constructor, you should add any child components, and
  // initialise any special settings that your component needs.
}

PeakFinder::~PeakFinder() {
}

void diff (std::vector<float> in, std::vector<float>& out) {
  out = std::vector<float> (in.size() - 1);

  for (size_t i = 1; i < in.size(); ++i)
    out[i - 1] = in[i] - in[i - 1];
}

void vectorElementsProduct (std::vector<float> a, std::vector<float> b, std::vector<float>& out) {
  out = std::vector<float> (a.size());

  for (size_t i = 0; i < a.size(); ++i)
    out[i] = a[i] * b[i];
}

void findIndicesLessThan (std::vector<float> in, float threshold, std::vector<int>& indices) {
  for (size_t i = 0; i < in.size(); ++i)
    if (in[i] < threshold)
      indices.push_back (i + 1);
}

void selectElementsFromIndices (std::vector<float> in, std::vector<int> indices, std::vector<float>& out) {
  for (size_t i = 0; i < indices.size(); ++i)
    out.push_back (in[static_cast<size_t> (indices[i])]);
}

void selectElementsFromIndices (std::vector<int> in, std::vector<int> indices, std::vector<int>& out) {
  for (size_t i = 0; i < indices.size(); ++i)
    out.push_back (in[static_cast<size_t> (indices[i])]);
}

void signVector (std::vector<float> in, std::vector<int>& out) {
  out = std::vector<int> (in.size());

  for (size_t i = 0; i < in.size(); ++i) {
    if (in[i] > 0)
      out[i] = 1;
    else if (in[i] < 0)
      out[i] = -1;
    else
      out[i] = 0;
  }
}

void scalarProduct (float scalar, std::vector<float> in, std::vector<float>& out) {
  out = std::vector<float> (in.size());

  for (size_t i = 0; i < in.size(); ++i)
    out[i] = scalar * in[i];
}

void PeakFinder::findPeaks (std::vector<float> x0, std::vector<int>& peakInds, bool includeEndpoints, float extrema) {
  int minIdx = distance (x0.begin(), min_element (x0.begin(), x0.end()));
  int maxIdx = distance (x0.begin(), max_element (x0.begin(), x0.end()));

  float sel = (x0[static_cast<size_t> (maxIdx)] - x0[static_cast<size_t> (minIdx)]) / 4.0;
  int len0 = x0.size();

  scalarProduct (extrema, x0, x0);

  std::vector<float> dx;
  diff (x0, dx);
  replace (dx.begin(), dx.end(), 0.0f, -PeakFinder::EPS);
  std::vector<float> dx0 (dx.begin(), dx.end() - 1);
  std::vector<float> dx0_1 (dx.begin() + 1, dx.end());
  std::vector<float> dx0_2;

  vectorElementsProduct (dx0, dx0_1, dx0_2);

  std::vector<int> ind;
  findIndicesLessThan (dx0_2, 0, ind); // Find where the derivative changes sign
  std::vector<float> x;
  float leftMin;
  int minMagIdx;
  float minMag;

  if (includeEndpoints) {
    selectElementsFromIndices (x0, ind, x);
    x.insert (x.begin(), x0[0]);
    x.insert (x.end(), x0[x0.size() - 1]);
    ind.insert (ind.begin(), 1);
    ind.insert (ind.end(), len0);
    minMagIdx = distance (x.begin(), std::min_element (x.begin(), x.end()));
    minMag = x[static_cast<size_t> (minMagIdx)];
    leftMin = minMag;
  } else {
    selectElementsFromIndices (x0, ind, x);
    if (x.size() > 2) {
      minMagIdx = distance (x.begin(), std::min_element (x.begin(), x.end()));
      minMag = x[static_cast<size_t> (minMagIdx)];
      leftMin = x[0] < x0[0] ? x[0] : x0[0];
    }
  }

  int len = x.size();

  if (len > 2) {
    float tempMag = minMag;
    bool foundPeak = false;
    int ii;

    if (includeEndpoints) {
      // Deal with first point a little differently since tacked it on
      // Calculate the sign of the derivative since we tacked the first
      //  point on it does not neccessarily alternate like the rest.
      std::vector<float> xSub0 (x.begin(), x.begin() + 3); //tener cuidado subvector
      std::vector<float> xDiff; //tener cuidado subvector
      diff (xSub0, xDiff);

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
    float maxPeaks = ceil ((float) len / 2.0);
    std::vector<int> peakLoc (maxPeaks, 0);
    std::vector<float> peakMag (maxPeaks, 0.0);
    int cInd = 1;
    int tempLoc;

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
      selectElementsFromIndices (ind, peakLocTmp, peakInds);
    }
  }
}

DidiProcessor::DidiProcessor() {
}

DidiProcessor::~DidiProcessor() {
}

void DidiProcessor::initialize(DidiSettings* didiSettingsPointer) {
  didiSettings = didiSettingsPointer;

  RelRingBuff = (didiSettings->XcorrWindowSize / didiSettings->bufferSize) + 1;
  didiSettings->MinDelaySplVal = didiSettings->maxDelayInSpl;
  didiSettings->pistasActivasParaAnalisis.resize (didiSettings->inChannels);

  for (int k = 0; k < didiSettings->inChannels; k++) {
    didiSettings->pistasActivasParaAnalisis.set (k, false);

    for (int y = 0; y < RelRingBuff; y++) {
      insertarEnCuadroBidimensional (&didiSettings->resultDelay, k, y, 0.0f);
      insertarEnCuadroBidimensional (&didiSettings->resultSum, k, y, 0.0f);
      insertarEnCuadroBidimensional (&didiSettings->resultCorr, k, y, 0.0f);
      insertarEnCuadroBidimensional (&didiSettings->resultFase, k, y, 0.0f);
      insertarEnCuadroBidimensional (&didiSettings->deltaPicoMax, k, y, 0.0f);
    }

    didiSettings->deltaSamples.set (k, 0);
  }
  BuffersDeMuestra.setSize (2, didiSettings->bufferSize * RelRingBuff);
}

void DidiProcessor::activarPistaParaAnalisis (int Ch) {
  didiSettings->pistasActivasParaAnalisis.set (Ch, true);
}

void DidiProcessor::desactivarPistaParaAnalisis (int Ch) {
  didiSettings->pistasActivasParaAnalisis.set (Ch, false);
}

void DidiProcessor::pushBuffer (juce::AudioBuffer<float>* inData) {
  juce::ignoreUnused (inData);
}

void DidiProcessor::AnalizarCanales() {
  for (int Ch = 0; Ch < didiSettings->inChannels; Ch++) {
    didiSettings->ampMaxInst.set (Ch, 0.0f);
    bool analizar = didiSettings->pistasActivasParaAnalisis.getUnchecked (Ch);
    if (analizar && libre) {
      delay = (didiSettings->XcorrWindowSize / 2) + 1;

      float maxDc = didiSettings->ringBuffer->getMax (Ch, delay, didiSettings->bufferSize, didiSettings->bufferSize);
      float maxDcAnt = didiSettings->ampMaxGlob.getUnchecked (Ch); // get last peak value
      if (maxDc > maxDcAnt) { // if new peak is bigger than last peak
        didiSettings->ampMaxGlob.set (Ch, maxDc); // add to array of peaks per channel
      } else if (maxDcAnt > didiSettings->tresholdDetect) { //else if bigger than treshold
        didiSettings->ampMaxGlob.set (Ch, maxDcAnt - 0.0005f); // reduce value from peak
      }

      float promDc = didiSettings->ringBuffer->getProm (Ch, didiSettings->XcorrWindowSize, didiSettings->XcorrWindowSize, didiSettings->bufferSize);

      float promDcAnt = didiSettings->ampProm.getUnchecked (Ch); // get last mean value
        //
      const float epsilon = 1e-6f; // const float epsilon = 1e-6f;
      if (std::abs (promDcAnt) > epsilon) { // if is not the first time
        didiSettings->ampProm.set (Ch, (promDcAnt + promDc) / 2); //set prom of two mean values
      } else
        didiSettings->ampProm.set (Ch, promDc); // else set actual mean value

      float tresholdInst = (didiSettings->ampMaxGlob.getUnchecked (Ch) * 0.5f) + (didiSettings->tresholdDetect * 0.5f);

      if (maxDc > tresholdInst) { // detectar pico señal // agragar max - prom > 50% max
        didiSettings->ampMaxInst.set (Ch, maxDc);
      }
    }
  }

  float max = 0.0f;
  float Chann = 0;
  for (int Ch = 0; Ch < 10; Ch++) {
    bool analizar = didiSettings->pistasActivasParaAnalisis.getUnchecked (Ch);
    float MaxAct = didiSettings->ampMaxInst.getUnchecked (Ch);
    if (analizar && MaxAct > max) {
      max = MaxAct;
      Chann = Ch;
    }
  }
  if (max > 0.000f) {
    applyXcorr (Chann);
  }
}

void DidiProcessor::applyXcorr (int Ch) {
  float maxDc = didiSettings->ampMaxInst.getUnchecked (Ch);
  float promDc = didiSettings->ampProm.getUnchecked (Ch);
  juce::ignoreUnused (maxDc);
  juce::ignoreUnused (promDc);

  delay = (didiSettings->XcorrWindowSize / 2) + 1;
  float maxDcRef = didiSettings->ringBuffer->getMax (didiSettings->trackRef, delay, didiSettings->bufferSize, didiSettings->bufferSize);
  float maxDcAntRef = didiSettings->ampMaxGlob.getUnchecked (didiSettings->trackRef);
  if (maxDcRef > maxDcAntRef) {
    didiSettings->ampMaxGlob.set (didiSettings->trackRef, maxDcRef);
  } else if (maxDcAntRef > didiSettings->tresholdDetect) {
    didiSettings->ampMaxGlob.set (didiSettings->trackRef, maxDcAntRef - 0.0005f);
  }
  float promDcRef = didiSettings->ringBuffer->getProm (didiSettings->trackRef, didiSettings->XcorrWindowSize, didiSettings->XcorrWindowSize, didiSettings->bufferSize);
  didiSettings->ampProm.set (didiSettings->trackRef, promDcRef);
  float tresholdInst = (didiSettings->ampMaxGlob.getUnchecked (didiSettings->trackRef) * 0.8f) + (didiSettings->tresholdDetect * 0.2f);
  juce::ignoreUnused (tresholdInst);
  if (maxDcRef > didiSettings->tresholdDetect * 0.8f) { // agragar max - prom > 50% max
    libre = false;
    didiSettings->ringBuffer->FetchMoreThanBufferSize (
      &BuffersDeMuestra,
      static_cast<uint32_t> (didiSettings->bufferSize),
      static_cast<uint32_t> (BuffersDeMuestra.getNumSamples()),
      BuffersDeMuestra.getNumSamples(),
      didiSettings->trackRef,
      0);
    didiSettings->ringBuffer->FetchMoreThanBufferSize (
      &BuffersDeMuestra,
      static_cast<uint32_t> (didiSettings->bufferSize),
      static_cast<uint32_t> (BuffersDeMuestra.getNumSamples()),
      BuffersDeMuestra.getNumSamples(),
      Ch,
      1);
    normalizar (&BuffersDeMuestra); // Normalizar

    xcorrRMVect (&BuffersDeMuestra, didiSettings->maxDelayInSpl); // Aplicar xCorr

    std::vector<int> out;

    fPeaks.findPeaks (XCorrResVect, out, false);
    obtenerinfoPicos (XCorrResVect, out);
    if (XCorrResDeltaPicos > 7) {
      insertarEnCuadroEstadistico (Ch, XCorrResDeltaPicos, 1.0f, XCorrResPosP1);
    }
    startTimer (50);
  }

  // }
}

void DidiProcessor::normalizar (juce::AudioBuffer<float>* pBuffersDeMuestra) {
  for (int Ch = 0; Ch < pBuffersDeMuestra->getNumChannels(); Ch++) {
    float maxSample = 0;
    float minSample = 0;
    float pico = 0;
    juce::ignoreUnused (pico);

    for (int smpl = 0; smpl < pBuffersDeMuestra->getNumSamples(); smpl++) {
      if (pBuffersDeMuestra->getSample (Ch, smpl) > maxSample) {
        maxSample = pBuffersDeMuestra->getSample (Ch, smpl);
        if (Ch == 1) {
          pico = smpl;
        }
      } else if (pBuffersDeMuestra->getSample (Ch, smpl) < minSample) {
        minSample = pBuffersDeMuestra->getSample (Ch, smpl);
        if (Ch == 1) {
          pico = smpl;
        }
      }
    }
    if (maxSample > (minSample * -1)) {
      pBuffersDeMuestra->applyGain (Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / maxSample);
    } else {
      pBuffersDeMuestra->applyGain (Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / (minSample * -1));
    }
  }
}

void DidiProcessor::xcorrRM (juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl) {
  bool normalizar = false;
  juce::ignoreUnused (maxDelayInSpl);

  // NORMALIZAR
  if (normalizar) {
    for (int Ch = 0; Ch < pBuffersDeMuestra->getNumChannels(); Ch++) {
      float maxSample = 0;
      float minSample = 0;
      float pico = 0;
      juce::ignoreUnused (pico);

      for (int smpl = 0; smpl < pBuffersDeMuestra->getNumSamples(); smpl++) {
        if (pBuffersDeMuestra->getSample (Ch, smpl) > maxSample) {
          maxSample = pBuffersDeMuestra->getSample (Ch, smpl);
          if (Ch == 1) {
            pico = smpl;
          }
        } else if (pBuffersDeMuestra->getSample (Ch, smpl) < minSample) {
          minSample = pBuffersDeMuestra->getSample (Ch, smpl);
          if (Ch == 1) {
            pico = smpl;
          }
        }
      }
      if (maxSample > (minSample * -1)) {
        pBuffersDeMuestra->applyGain (Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / maxSample);
      } else {
        pBuffersDeMuestra->applyGain (Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / (minSample * -1));
      }
    }
  }

  const float* ptrA = pBuffersDeMuestra->getReadPointer (0);
  const float* ptrB = pBuffersDeMuestra->getReadPointer (1);

  int numSamples = pBuffersDeMuestra->getNumSamples();
  XCorrRes.clear();
  int xsdf = 0;

  for (int posCalc = numSamples - maxDelayInSpl; posCalc < numSamples + maxDelayInSpl; posCalc++) {
    float sum = 0.0f;
    int numCalc = 0;

    if (posCalc <= numSamples) {
      numCalc = posCalc;
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[calc] * ptrB[(numSamples - numCalc) + calc];
      }
    } else {
      numCalc = numSamples - (posCalc - numSamples);
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[(numSamples - numCalc) + calc] * ptrB[calc];
      }
    }
    XCorrRes.add (sum);
    xsdf++;
  }
}

void DidiProcessor::xcorrRMVect (juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl) {
  bool normalizar = false;
  XCorrResVect.clear();
  juce::ignoreUnused (normalizar);

  const float* ptrA = pBuffersDeMuestra->getReadPointer (0);
  const float* ptrB = pBuffersDeMuestra->getReadPointer (1);

  int numSamples = pBuffersDeMuestra->getNumSamples();
  XCorrRes.clear();
  int xsdf = 0;

  for (int posCalc = numSamples - maxDelayInSpl; posCalc < numSamples + maxDelayInSpl; posCalc++) {
    float sum = 0.0f;
    int numCalc = 0;

    if (posCalc <= numSamples) {
      numCalc = posCalc;
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[calc] * ptrB[(numSamples - numCalc) + calc];
      }
    } else {
      numCalc = numSamples - (posCalc - numSamples);
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[(numSamples - numCalc) + calc] * ptrB[calc];
      }
    }
    XCorrResVect.push_back (sum);
    xsdf++;
  }
}

float DidiProcessor::obtenerDeltaPicos (std::vector<float> inVect, std::vector<int> outVect) {
  float max1 = 0.0f;
  float max2 = 0.0f;

  for (size_t i = 0; i < outVect.size(); ++i) {
    float actVal = inVect[static_cast<size_t> (outVect[i])];
    if (actVal > max1) {
      max2 = max1;
      max1 = actVal;
    } else if (actVal > max2) {
      max2 = actVal;
    }
  }
  float porc = ((max1 - max2) * 100) / max1;
  return porc;
}

float DidiProcessor::obtenerMaxPico (std::vector<float> inVect, std::vector<int> outVect) {
  float max1 = 0.0f;
  for (size_t i = 0; i < outVect.size(); ++i) {
    float actVal = inVect[static_cast<size_t> (outVect[i])];
    if (actVal > max1) {
      max1 = actVal;
    }
  }
  return max1;
}

void DidiProcessor::obtenerinfoPicos (std::vector<float> inVect, std::vector<int> outVect) {
  float max1 = 0.0f;
  float max2 = 0.0f;
  int pos1 = 0;
  int pos2 = 0;

  for (size_t i = 0; i < outVect.size(); ++i) {
    float actVal = inVect[static_cast<size_t> (outVect[i])];
    if (actVal > max1) {
      max2 = max1;
      pos2 = pos1;
      max1 = actVal;
      pos1 = outVect[i];
    } else if (actVal > max2) {
      max2 = actVal;
      pos2 = outVect[i];
    }
  }
  XCorrResDeltaPicos = ((max1 - max2) * 100) / max1;
  XCorrResPosP1 = pos1 - didiSettings->maxDelayInSpl;
  XCorrResPosP2 = pos2 - didiSettings->maxDelayInSpl;
}

void DidiProcessor::timerCallback() {
  libre = true;
  stopTimer();
}

void DidiProcessor::insertarEnCuadroEstadistico (int Ch, float deltaCorr, float fase, float delayAmount) {
  bool noHubo = true;

  for (int i = 0; i < RelRingBuff; i++) {
    float delayAct = obtenerDeCuadroBidimensional (&didiSettings->resultDelay, Ch, i);
    float factDeltaPicoMax = 0.0f;

    float deltaPicoMaxAct = obtenerDeCuadroBidimensional (&didiSettings->deltaPicoMax, Ch, i);
    if (deltaPicoMaxAct > 0) {
      factDeltaPicoMax = deltaCorr / deltaPicoMaxAct;
    } else
      factDeltaPicoMax = 1.0f;

    if (delayAct - 20 < delayAmount && delayAct + 20 > delayAmount) {
      insertarEnCuadroBidimensional (&didiSettings->resultDelay, Ch, i, (delayAct + delayAmount) / 2);
      insertarEnCuadroBidimensional (&didiSettings->resultCorr, Ch, i, (obtenerDeCuadroBidimensional (&didiSettings->resultCorr, Ch, i) + deltaCorr) / 2);

      if (deltaPicoMaxAct < deltaCorr) {
        insertarEnCuadroBidimensional (&didiSettings->deltaPicoMax, Ch, i, deltaCorr);
      } else
        insertarEnCuadroBidimensional (&didiSettings->deltaPicoMax, Ch, i, deltaPicoMaxAct - 0.0001f);

      float resultSumAct = obtenerDeCuadroBidimensional (&didiSettings->resultSum, Ch, i);

      if (resultSumAct < 10) {
        insertarEnCuadroBidimensional (&didiSettings->resultSum, Ch, i, resultSumAct + factDeltaPicoMax);
      }

      noHubo = false;
    } else {
      float resSumAct = obtenerDeCuadroBidimensional (&didiSettings->resultSum, Ch, i);
      if (resSumAct > 0) {
        insertarEnCuadroBidimensional (&didiSettings->resultSum, Ch, i, resSumAct - factDeltaPicoMax);
      }
    }
  }

  if (noHubo) {
    int sumTemp = 20;
    int pos = 0;
    for (int o = 0 + 1; o < RelRingBuff; o++) {
      float resSumAct = obtenerDeCuadroBidimensional (&didiSettings->resultSum, Ch, o);
      if (sumTemp > resSumAct) {
        sumTemp = resSumAct;
        pos = o;
      }
    }

    insertarEnCuadroBidimensional (&didiSettings->resultCorr, Ch, pos, deltaCorr);
    insertarEnCuadroBidimensional (&didiSettings->resultFase, Ch, pos, fase);
    insertarEnCuadroBidimensional (&didiSettings->resultSum, Ch, pos, 1.0f);
    insertarEnCuadroBidimensional (&didiSettings->resultDelay, Ch, pos, delayAmount);
  }

  float coutSum = 0.0f;
  float coutCorr = 0.0f;
  float coutDelay = 0.0f;

  for (int o = 0; o < RelRingBuff; o++) {
    if (obtenerDeCuadroBidimensional (&didiSettings->resultSum, Ch, o) > coutSum) {
      coutSum = obtenerDeCuadroBidimensional (&didiSettings->resultSum, Ch, o);
      coutCorr = obtenerDeCuadroBidimensional (&didiSettings->resultCorr, Ch, o);
      coutDelay = obtenerDeCuadroBidimensional (&didiSettings->resultDelay, Ch, o);
    }
  }

  float CorrSumIdxCh = didiSettings->CorrSumIdx.getUnchecked (Ch);
  if (coutSum > CorrSumIdxCh) {
    didiSettings->deltaSamples.set (Ch, coutDelay);

    int max = 0;
    int min = 800;

    for (int i = 1; i < didiSettings->deltaSamples.size(); i++) {
      int numAct = didiSettings->deltaSamples.getUnchecked (i);
      if (numAct > max) {
        max = numAct;
      } else if (numAct < min) {
        min = numAct;
      }
    }

    if (didiSettings->MinDelaySplVal > min || didiSettings->MinDelaySplVal < min - 20) {
      didiSettings->MinDelaySplVal = min;
    }

    int delayAct = 0;
    int delayAnt = didiSettings->DelaysArrayAct.getUnchecked (Ch);
    juce::ignoreUnused (delayAnt);
    if (didiSettings->MinDelaySplVal < 0) {
      didiSettings->DelaysArrayAct.set (0, std::abs (didiSettings->MinDelaySplVal));
      for (int i = 1; i < didiSettings->deltaSamples.size(); i++) {
        delayAct = std::abs (didiSettings->deltaSamples.getUnchecked (i) - didiSettings->MinDelaySplVal);
        didiSettings->DelaysArrayAct.set (i, delayAct);
      }
    } else {
      didiSettings->DelaysArrayAct.set (0, 0);
      for (int i = 1; i < didiSettings->deltaSamples.size(); i++) {
        delayAct = didiSettings->deltaSamples.getUnchecked (i);
        didiSettings->DelaysArrayAct.set (i, delayAct);
      }
    }

    std::cout << Ch;
    std::cout << "    ";
    std::cout << coutDelay;
    std::cout << "    countSum: ";
    std::cout << coutSum;
    std::cout << "    DelayRef: ";
    std::cout << didiSettings->DelaysArrayAct.getUnchecked (0);
    std::cout << "    DelayCh: ";
    std::cout << didiSettings->DelaysArrayAct.getUnchecked (Ch);
    std::cout << "\n";
    if (CorrSumIdxCh <= 3) {
      didiSettings->CorrSumIdx.set (Ch, CorrSumIdxCh + 0.5f);
    }
  }

  juce::ignoreUnused (coutCorr);
}

juce::Array<bool>* DidiProcessor::ObtenerPistasActivasParaAnalisis() {
  return &didiSettings->pistasActivasParaAnalisis;
}
