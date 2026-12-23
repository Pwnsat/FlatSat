from _isl_lib import build_spp_tc, build_isl_frame, ISL_FLAG_BEACON


def test_spp_tc_header_length_field():
    # CCSDS data length field is (len-1); SET_THRUSTER payload is 3 bytes.
    spp = build_spp_tc(0x04, bytes([0x00, 0xFA, 0x19]))
    assert len(spp) == 6 + 3
    assert int.from_bytes(spp[4:6], "big") == 3 - 1


def test_isl_frame_header_layout():
    spp = build_spp_tc(0x01, b"")
    frame = build_isl_frame(src=0x0A, dst=0x0B, ttl=4, counter=0x12,
                            flags=0, hops=[0x0A], spp=spp)
    assert frame[1] == 0x0A          # src
    assert frame[2] == 0x0B          # dst
    assert frame[3] == 4             # ttl
    assert int.from_bytes(frame[4:6], "big") == 0x12  # counter BE
    assert frame[6] == 1             # hop_count
    assert frame[7] == 0             # reserved
    assert frame[8] == 0x0A          # the one hop
    assert frame[9:] == spp          # SPP follows the hop list


def test_beacon_flag_in_version_flags_nibble():
    frame = build_isl_frame(src=0x0A, dst=0xFF, ttl=1, counter=0,
                            flags=ISL_FLAG_BEACON, hops=[0x0A], spp=b"")
    assert frame[0] & 0x0F == ISL_FLAG_BEACON
