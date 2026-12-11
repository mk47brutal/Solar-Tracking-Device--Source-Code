// Where the sun is, from the tracker's saved coordinates and this device's clock.
// Low-precision solar ephemeris (about 1° accuracy), enough to show sun direction next to
// the panel's position. Azimuth is degrees clockwise from north; elevation above the horizon.
const RAD = Math.PI / 180;

export function sunPosition(
  when: number,
  lat: number,
  lon: number,
): { azimuth: number; elevation: number } {
  const d = when / 86400000 + 2440587.5 - 2451545.0; // days since J2000.0
  const g = (357.529 + 0.98560028 * d) * RAD;
  const q = 280.459 + 0.98564736 * d;
  const l = (q + 1.915 * Math.sin(g) + 0.02 * Math.sin(2 * g)) * RAD;
  const e = (23.439 - 0.00000036 * d) * RAD;
  const ra = Math.atan2(Math.cos(e) * Math.sin(l), Math.cos(l));
  const dec = Math.asin(Math.sin(e) * Math.sin(l));
  const gmst = (18.697374558 + 24.06570982441908 * d) * 15 * RAD;
  const ha = gmst + lon * RAD - ra;
  const phi = lat * RAD;
  const el = Math.asin(
    Math.sin(phi) * Math.sin(dec) + Math.cos(phi) * Math.cos(dec) * Math.cos(ha),
  );
  const az = Math.atan2(
    -Math.sin(ha),
    Math.tan(dec) * Math.cos(phi) - Math.sin(phi) * Math.cos(ha),
  );
  return { azimuth: (((az / RAD) % 360) + 360) % 360, elevation: el / RAD };
}

export function compass(az: number): string {
  const names = ["N", "NE", "E", "SE", "S", "SW", "W", "NW"];
  return names[Math.round(az / 45) % 8] ?? "N";
}
