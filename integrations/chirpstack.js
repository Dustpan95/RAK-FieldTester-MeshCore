// ChirpStack v4 device-profile codec for Field 01 survey uplinks.
// Input is the decrypted application payload of an authorized device.
function decodeUplink(input) {
    if (!input || input.fPort !== 10)
        return {errors: ["Expected Field 01 survey on FPort 10"]};
    var b = input.bytes;
    if (!b || b.length !== 11)
        return {errors: ["Expected 11 survey bytes"]};
    for (var i = 0; i < b.length; ++i) {
        if ((b[i] & 255) !== b[i])
            return {errors: ["Invalid survey byte"]};
    }
    if (b[2] > 1)
        return {errors: ["Invalid GNSS fix flag"]};
    var data = {sequence: (b[0] << 8) | b[1], fix: b[2] === 1};
    if (!data.fix)
        return {data: data};
    function signed32(i) {
        return (b[i] << 24) | (b[i + 1] << 16) | (b[i + 2] << 8) | b[i + 3];
    }
    var lat = signed32(3), lon = signed32(7);
    if (Math.abs(lat) > 900000000 || Math.abs(lon) > 1800000000)
        return {errors: ["Coordinates outside WGS84 bounds"]};
    data.latitude = lat / 10000000;
    data.longitude = lon / 10000000;
    return {data: data};
}
