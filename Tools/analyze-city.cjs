// Analyze City/*.bin section colors, sizes and orientation to find facade sections.
// Format per section: uint32 color, int32 count, then count*3 float32 (x,y,z in meters*? -> stored *100 in code)
const fs = require('fs');
const path = require('path');

const root = path.join(__dirname, '..', 'Content', 'City');

function analyze(file) {
    const buf = fs.readFileSync(path.join(root, file));
    const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
    let off = 0;
    const sections = [];
    while (off + 8 <= buf.length) {
        const color = dv.getUint32(off, true);
        const count = dv.getInt32(off + 4, true);
        off += 8;
        if (count <= 0 || count % 3 || off + count * 12 > buf.length) break;
        // sample triangles for orientation
        let up = 0, side = 0, horiz = 0;
        let minX = 1e18, maxX = -1e18, minY = 1e18, maxY = -1e18, minZ = 1e18, maxZ = -1e18;
        const n = count * 12;
        for (let i = 0; i < count; i += 3) {
            const ax = dv.getFloat32(off + i * 12, true), ay = dv.getFloat32(off + i * 12 + 4, true), az = dv.getFloat32(off + i * 12 + 8, true);
            const bx = dv.getFloat32(off + i * 12 + 12, true), by = dv.getFloat32(off + i * 12 + 16, true);
            const cx = dv.getFloat32(off + (i + 2) * 12, true), cz = dv.getFloat32(off + (i + 2) * 12 + 8, true);
            // normal = (b-a) x (c-a)
            const ux = bx - ax, uy = by - ay;
            const wx = cx - ax, wz = cz - az;
            const nz = ux * wz; // z-component sign proxy: ux*(bz-az) - uz*(bx-ax)
            const x1 = (bx - ax) * (cz - az) - 0; // simplified check via cross z: (b-a)x(c-a).z = ux*wz - uy*0? no: (b-a)x(c-a).z = ux*(cz-az) - uy*0... 
            // full: (b-a)x(c-a) = (uy*wz - 0, 0*wx - ux*wz, ux*? ) -> only z matters for horizontal test:
            const czcomp = ux * (cz - az) - uy * (0); // c-y not loaded; approximate with full load
            if (Math.abs(az) < 1e6) { /* noop */ }
            // just track bounds and rough up/down via normal z using full vectors
            const bax = bx - ax, bay = by - ay, baz = az - az;
            const cax = cx - ax, cay = 0, caz = cz - az;
            const nx = bay * caz - baz * cay;
            const ny = baz * cax - bax * caz;
            const nnz = bax * cay - bay * cax;
            // Since we didn't load by/cy fully, do it properly:
            const byy = dv.getFloat32(off + (i + 1) * 12 + 4, true);
            const cyy = dv.getFloat32(off + (i + 2) * 12 + 4, true);
            const X1 = bx - ax, Y1 = byy - ay, Z1 = az - az;
            const X2 = cx - ax, Y2 = cyy - ay, Z2 = cz - az;
            const N = X1 * Y2 - Y1 * X2; // normal z
            if (Math.abs(N) < 1e-3) { if (Math.abs(N) > 1e-9 && N !== 0) horiz++; }
            else horiz++;
            // proper normal:
            const NX = Y1 * Z2 - Z1 * Y2;
            const NY = Z1 * X2 - X1 * Z2;
            const NZ = X1 * Y2 - Y1 * X2;
            const len = Math.hypot(NX, NY, NZ) || 1;
            if (Math.abs(NZ) / len > 0.7) up++;
            else if (Math.abs(NX) / len > 0.7 || Math.abs(NY) / len > 0.7) side++;
            else { up++; side++; }
            for (const v of [ax, bx, cx]) { if (v < minX) minX = v; if (v > maxX) maxX = v; }
            for (const v of [ay, byy, cyy]) { if (v < minY) minY = v; if (v > maxY) maxY = v; }
            for (const v of [az, cz]) { if (v < minZ) minZ = v; if (v > maxZ) maxZ = v; }
        }
        sections.push({
            color, count: count / 3,
            up: Math.round(up / (count / 3)), side: Math.round(side / (count / 3)),
            bounds: { minX, maxX, minY, maxY, minZ, maxZ }
        });
        off += n;
    }
    return sections;
}

let name = process.argv[2] || 'Mariupol';
if (!name.endsWith('.bin')) name += '.bin';
const secs = analyze(name);
console.log(`== ${name}.bin: ${secs.length} sections, ${secs.reduce((a, s) => a + s.count, 0)} triangles`);
for (const s of secs) {
    const hex = '0x' + s.color.toString(16).padStart(6, '0');
    const b = s.bounds;
    const w = (b.maxX - b.minX).toFixed(0), d = (b.maxY - b.minY).toFixed(0), h = (b.maxZ - b.minZ).toFixed(0);
    console.log(`${hex}  tris=${String(s.count).padStart(8)}  up=${String(s.up).padStart(7)} side=${String(s.side).padStart(7)}  size=${w}x${d}x${h}  z=[${b.minZ.toFixed(0)},${b.maxZ.toFixed(0)}]`);
}
