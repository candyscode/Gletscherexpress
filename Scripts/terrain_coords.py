"""WGS84 (lat/lon) -> MGI / Austria GK M28 (EPSG:31254): Helmert (EPSG:1618, Position Vector) + Gauss-Krüger auf Bessel.
Genauigkeit wenige Meter - reicht für die Lage des Geländes um die Bergstation."""
import math


def _geod_to_ecef(lat, lon, h, a, f):
    e2 = f * (2 - f)
    n = a / math.sqrt(1 - e2 * math.sin(lat) ** 2)
    return ((n + h) * math.cos(lat) * math.cos(lon), (n + h) * math.cos(lat) * math.sin(lon), (n * (1 - e2) + h) * math.sin(lat))


def _ecef_to_geod(x, y, z, a, f):
    e2 = f * (2 - f)
    lon = math.atan2(y, x)
    p = math.hypot(x, y)
    lat = math.atan2(z, p * (1 - e2))
    for _ in range(8):
        n = a / math.sqrt(1 - e2 * math.sin(lat) ** 2)
        lat = math.atan2(z + e2 * n * math.sin(lat), p)
    return lat, lon


def wgs84_to_m28(lat_deg, lon_deg):
    a_w, f_w = 6378137.0, 1 / 298.257223563
    a_b, f_b = 6377397.155, 1 / 299.1528128
    x, y, z = _geod_to_ecef(math.radians(lat_deg), math.radians(lon_deg), 0.0, a_w, f_w)
    # WGS84 -> MGI: Umkehr von EPSG:1618 (MGI->WGS84: 577.326, 90.129, 463.919 m; 5.137, 1.474, 5.297"; 2.4232 ppm)
    tx, ty, tz = -577.326, -90.129, -463.919
    sec = math.pi / 180 / 3600
    rx, ry, rz = -5.137 * sec, -1.474 * sec, -5.297 * sec
    s = -2.4232e-6
    x2 = tx + (1 + s) * (x - rz * y + ry * z)
    y2 = ty + (1 + s) * (rz * x + y - rx * z)
    z2 = tz + (1 + s) * (-ry * x + rx * y + z)
    lat, lon = _ecef_to_geod(x2, y2, z2, a_b, f_b)
    # Gauss-Krüger, Mittelmeridian 10°20' E, k0 = 1, FE 0, FN -5 000 000
    lon0 = math.radians(10 + 20 / 60)
    e2 = f_b * (2 - f_b)
    ep2 = e2 / (1 - e2)
    n = a_b / math.sqrt(1 - e2 * math.sin(lat) ** 2)
    t = math.tan(lat) ** 2
    c = ep2 * math.cos(lat) ** 2
    A = (lon - lon0) * math.cos(lat)
    e4, e6 = e2 * e2, e2 * e2 * e2
    m = a_b * ((1 - e2 / 4 - 3 * e4 / 64 - 5 * e6 / 256) * lat - (3 * e2 / 8 + 3 * e4 / 32 + 45 * e6 / 1024) * math.sin(2 * lat)
               + (15 * e4 / 256 + 45 * e6 / 1024) * math.sin(4 * lat) - (35 * e6 / 3072) * math.sin(6 * lat))
    east = n * (A + (1 - t + c) * A ** 3 / 6 + (5 - 18 * t + t * t + 72 * c - 58 * ep2) * A ** 5 / 120)
    north = m + n * math.tan(lat) * (A * A / 2 + (5 - t + 9 * c + 4 * c * c) * A ** 4 / 24
                                    + (61 - 58 * t + t * t + 600 * c - 330 * ep2) * A ** 6 / 720)
    return east, north - 5000000.0


if __name__ == "__main__":
    for name, la, lo in (("Berg", 46.9269601, 10.8796103), ("Tal", 46.9583193, 10.8714481)):
        e, n = wgs84_to_m28(la, lo)
        print("%s E=%.1f N=%.1f" % (name, e, n))
