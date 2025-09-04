#include <vector>
#include <algorithm>
#include <cmath>

#include "DidiCompensate/dsp/PeakFinder.h"
#include "DidiCompensate/core/Utils.h"

namespace audio_plugin::dsp {
std::vector<int> PeakFinder::findPeaks(std::vector<float> x0, bool includeEndpoints, float extrema) const
{
    if(x0.size() < 3) {
        return {};
    }

    auto minIt = std::ranges::min_element(x0);
    auto maxIt = std::ranges::max_element(x0);

    auto minIdx = std::ranges::distance(x0.begin(), minIt);
    auto maxIdx = std::ranges::distance(x0.begin(), maxIt);

    auto sel = (x0[(size_t) maxIdx] - x0[(size_t) minIdx]) / 4.0;
    auto len0 = x0.size();

    x0 = core::scalarProduct(extrema, x0);

    auto dx = core::diff(x0);

    std::ranges::replace(
        dx.begin(),
        dx.end(),
        0.0f,
        -PeakFinder::
            EPS); // avoid having exact zeros in the difference vector (which can make peak detection ambiguous)
    std::vector<float> dxHead(dx.begin(), dx.end() - 1);
    std::vector<float> dxTail(dx.begin() + 1, dx.end());

    auto signProduct = core::vectorElementsProduct(dxHead, dxTail);
    auto negativeIndices = core::findIndicesLessThan(signProduct, 0);

    auto baselineLeftValue = 0.f;
    size_t minMagIdx = 0;
    auto minMag = 0.f;

    auto x = core::selectElementsFromIndices(x0, negativeIndices);
    if(x.size() <= 2) {
        return {};
    }
    if(includeEndpoints) {
        x.insert(x.begin(), x0[0]);
        x.insert(x.end(), x0[x0.size() - 1]);

        negativeIndices.insert(negativeIndices.begin(), 1);
        negativeIndices.insert(negativeIndices.end(), (int) len0);

        minMagIdx = (size_t) std::ranges::distance(x.begin(), std::ranges::min_element(x.begin(), x.end()));
        minMag = x[minMagIdx];
        baselineLeftValue = minMag;
    } else {
        if(x.size() > 2) {
            minMagIdx = (size_t) std::ranges::distance(x.begin(), std::ranges::min_element(x.begin(), x.end()));
            minMag = x[minMagIdx];
            baselineLeftValue = std::min(x[0], x0[0]);
        }
    }

    auto len = x.size();
    if(len > 2) {
        if(includeEndpoints) {
            std::vector<float> xSub0(x.begin(), x.begin() + 3);

            auto xDiff = core::diff(xSub0);
            auto signDx = core::signVector(xDiff);

            if(signDx[0] <= 0) {
                if(signDx[0] == signDx[1]) {
                    x.erase(x.begin() + 1);
                    negativeIndices.erase(negativeIndices.begin() + 1);
                    len = len - 1;
                }
            } else {
                if(signDx[0] == signDx[1]) {
                    x.erase(x.begin());
                    negativeIndices.erase(negativeIndices.begin());
                    len = len - 1;
                }
            }
        }

        size_t j = (x[0] >= x[1]) ? 0 : 1;

        bool foundPeak = false;
        auto peakCandidateValue = minMag;

        auto maxPeaks = ceil((float) len / 2.0);
        std::vector<size_t> peakLog((size_t) maxPeaks, 0);
        std::vector<float> peakMag((size_t) maxPeaks, 0.0);

        size_t peakCount = 1;
        size_t peakCandidateIndex = 0;

        while(j < len) {
            j++;
            if(foundPeak) {
                peakCandidateValue = minMag;
                foundPeak = false;
            }

            if(x[j - 1] > peakCandidateValue && x[j - 1] > baselineLeftValue + sel) {
                peakCandidateIndex = j - 1;
                peakCandidateValue = x[j - 1];
            }

            if(j == len) {
                break;
            }

            j++;
            if(! foundPeak && peakCandidateValue > sel + x[j - 1]) {
                foundPeak = true;
                baselineLeftValue = x[j - 1];
                peakLog[peakCount - 1] = peakCandidateIndex;
                peakMag[peakCount - 1] = peakCandidateValue;
                peakCount++;
            } else if(x[j - 1] < baselineLeftValue) {
                baselineLeftValue = x[j - 1];
            }
        }

        if(includeEndpoints) {
            if(x[x.size() - 1] > peakCandidateValue && x[x.size() - 1] > baselineLeftValue + sel) {
                peakLog[peakCount - 1] = len - 1;
                peakMag[peakCount - 1] = x[x.size() - 1];
                peakCount++;
            } else if(! foundPeak && peakCandidateValue > minMag) {
                peakLog[peakCount - 1] = peakCandidateIndex;
                peakMag[peakCount - 1] = peakCandidateValue;
                peakCount++;
            }
        } else if(! foundPeak) {
            auto minAux = std::min(x0.back(), x.back());
            if(x.back() > peakCandidateValue && x.back() > baselineLeftValue + sel) {
                peakLog[peakCount - 1] = len - 1;
                peakMag[peakCount - 1] = x[x.size() - 1];
                peakCount++;
            } else if(peakCandidateValue <= minAux + sel) {
                peakLog[peakCount - 1] = peakCandidateIndex;
                peakMag[peakCount - 1] = peakCandidateValue;
                peakCount++;
            }
        }

        if(peakCount > 0) {
            std::vector<int> peakLogTmp(peakLog.begin(), peakLog.begin() + (long) peakCount - 1);
            return core::selectElementsFromIndices(negativeIndices, peakLogTmp);
        }

        return {};
    }

    return {};
}
} // namespace audio_plugin::dsp
