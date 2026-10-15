# 숲 바닥 조화 보정

내장 imagegen으로 forest-ground-v1.png를 교체했다. 초원과 같은 풀/종이 질감에
조금 더 깊은 올리브색을 사용하고 기존의 짙은 흙·뿌리·큰 낙엽 무늬를 제거했다.
1254x1254 크기와 기존 런타임 경로를 유지한다. 다른 지형/장식/생성 확률은 변경하지 않았다.
정지 이미지와 파일 크기 확인만 수행했으며 빌드·실행·반복 경계 테스트는 하지 않았다.

Use case: style-transfer. Asset: replacement FOREST GROUND texture for current cozy game. Image1 GRASSLAND is authoritative brightness, scale, softness and density STYLE reference; image2 old FOREST is edit target whose excessive dark brown busy pattern must be replaced. Create one opaque full-bleed square top-down ground material, same canvas dimensions as inputs. Base muted moss/sage olive-green, only slightly darker/cooler than grassland (about 10-15% darker, NOT black/brown). Soft broad watercolor/paper variation, low contrast, sparse tiny short grass strokes and VERY few small muted leaf marks. Remove ALL thick roots, large leaf silhouettes, heavy dark outlines, cracks, muddy brown stripes, dense speckles and large patches. At least 85% visually calm green ground; delicate ochre soil flecks at most 5%. Same cozy handpainted earthy finish as grassland, easily readable under characters and trees. Uniform brightness all edges, seamless repeat intended, no center focal feature. No objects, trees, rocks, characters, UI, perspective, borders, shadows, vignette, labels or transparency. Make forest belong to SAME material family as grassland, not a noisy dark carpet.
