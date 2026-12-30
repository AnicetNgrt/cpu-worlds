"""Reads measured reflectance from USGS Spectral Library 7 (public domain) and turns it into linear Rec.709 under daylight (D65).
spectra.py <library folder> <pattern>...   prints the colour of every matching sample."""
import pathlib, re, sys
import numpy as np

NM = np.arange(380, 731, 10.)
D65 = np.array([49.98, 54.65, 82.75, 91.49, 93.43, 86.68, 104.86, 117.01, 117.81, 114.86, 115.92, 108.81, 109.35, 107.80, 104.79, 107.69, 104.41, 104.05,
                100, 96.33, 95.79, 88.69, 90.01, 89.60, 87.70, 83.29, 83.70, 80.03, 80.21, 82.28, 78.28, 69.72, 71.61, 74.35, 61.60, 69.89])


def _lobe(x, peak, low, high):
    return np.exp(-0.5 * ((x - peak) * np.where(x < peak, low, high)) ** 2)


def eye(x):  # CIE 1931, fit by Wyman, Sloan and Shirley (2013)
    return np.array([1.056 * _lobe(x, 599.8, .0264, .0323) + .362 * _lobe(x, 442, .0624, .0374) - .065 * _lobe(x, 501.1, .0490, .0382),
                     .821 * _lobe(x, 568.8, .0213, .0247) + .286 * _lobe(x, 530.9, .0613, .0322),
                     1.217 * _lobe(x, 437, .0845, .0278) + .681 * _lobe(x, 459, .0385, .0725)])


REC709 = np.array([[3.2404542, -1.5371385, -.4985314], [-.9692660, 1.8760108, .0415560], [.0556434, -.2040259, 1.0572252]])
_RGB = REC709 @ (eye(NM) * D65)
_RGB /= _RGB.sum(1, keepdims=True)  # a white surface is exactly 1, 1, 1


def rgb(reflectance):
    return np.clip(_RGB @ reflectance, 1e-3, 1)


class Library:
    def __init__(self, folder):
        self.files = sorted(p for p in pathlib.Path(folder).rglob('*.txt') if 'errorbars' not in str(p) and 'Wavelengths' not in p.name)
        self.waves = {}
        for key, name in (('BECK', 'BECK'), ('ASD', 'ASD'), ('AVIRIS', 'AVIRIS')):
            self.waves[key] = self._numbers(next(pathlib.Path(folder).rglob(f'*Wavelengths_{name}*.txt'))) * 1000

    @staticmethod
    def _numbers(path):
        return np.array(path.read_text().split('\n', 1)[1].split(), float)

    def find(self, pattern):
        return [p for p in self.files if re.search(pattern, p.name) and re.search('BECK|ASD|AVIRIS', p.name)]

    def read(self, path):
        w = self.waves[re.search('BECK|ASD|AVIRIS', path.name)[0]]
        r = self._numbers(path)
        good = r > -1
        return np.clip(np.interp(NM, w[good], r[good]), 1e-4, .9999)

    def mean(self, pattern):
        found = self.find(pattern)
        if not found:
            raise SystemExit(f'nothing matches {pattern}')
        return np.mean([self.read(p) for p in found], 0)


if __name__ == '__main__':
    lib = Library(sys.argv[1])
    for pattern in sys.argv[2:]:
        for p in lib.find(pattern):
            print(f'{p.name[9:-4]:48s}', *(f'{v:6.3f}' for v in rgb(lib.read(p))))
