"""Lower edge of the small Sly portrait on Carmelita's pause screen.
Station coordinates are in the native wrapper's 522-unit design space.
Each cross-section gives X, jaw fill boundary, silhouette boundary.
The existing renderer draws blue backing, two sampled grays and ink.
"""
import struct
# Shallow straight base from the neck to x=340, a short bevel,
# then a single rising diagonal into the cheek. Keep the ink heavy
# enough at the corner to match the native cheek and neck lines.
# Keep the fill unchanged. Add 1.5 units on the base, 2.5 on
# the steeper slope, tapering into the neck and cheek at each end.
stations = [
 (294,464,475.5), (298,468,477), (302,468.5,476.5),
 (304.5,468.5,476.5), (310,468,476), (318,467,475),
 (326,466,474), (334,465,473), (340,464.5,472),
 (342,463,471.5), (344,460,471), (346,457,469),
 (348,454,466), (350,451,463), (352,448,460),
 (354,445,457), (356,443,454), (360,441,452),
 (364,439,449.5), (368,437,447.5), (372,435.5,445.5),
 (376,434,443.5), (380,432,441), (384,430,438.5),
 (388,428,435.5), (390,427.5,435), (391,427.5,435.5)
]
# Top of both fill strips overlaps the authored gray. Bottom of the
# blue strip covers the former contour without touching the collar.
top = [148,148,148,148,146,144,139,135,133,130,121,110,100,
       98,96,94,92,88,85,82,79,76,73,69,67,66]
bottom = [180,181,182,182,180,178,175,170,169,168,167,166,165,
          164,162,160,158,154,149,143,135,127,118,108,104,103]
previous=bytes.fromhex('3c90a7449ba64c9aa55199a45c98a36c96a17c949f8c929d9c909ba0909ba48691a87b86ac707bb06671b4646fb8636ebc616cc0606bc85c67d05964d85661e0535ee8505bf04d58f84954fc4853fe47579494949492908e8b8a82776c62605f5d5c5855524f4c49454342b4b5b6b6b4b2afaaa9a8a7a6a5a4a2a09e9a958f877f766c6867')
def guide():
 assert len(stations)==27 and len(top)==len(bottom)==26
 rows=bytearray()
 for j,(x,y,z) in enumerate(stations):
  assert y<z and (not j or stations[j-1][0]<x)
  if j:assert top[j-1]<2*(y-392)<2*(z-392)<bottom[j-1]
  rows.extend(struct.pack('3B',int(2*(x-264)),int(2*(y-392)),int(2*(z-392))))
 return bytes(rows)+bytes(top)+bytes(bottom)
