# Bass Chef: 베이스 부스트 VST3 플러그인

저음을 부스트할수록 셰프 캐릭터의 동작이 커지는 VST3 플러그인입니다.

## 동작 단계

캐릭터의 동작은 **실제로 들어오는 저음의 크기 × 부스트 양**으로 결정됩니다.
소리가 없으면 BOOST를 최대로 올려도 캐릭터는 가만히 있습니다.

| 단계 | ACTION | 동작 |
|---|---|---|
| CHILL | 0–16% | 가만히 서 있거나 어깨를 으쓱함 |
| STROLL | 16–34% | 걷기 |
| COOKING | 34–54% | 프라이팬 요리 |
| RUSH! | 54–74% | 달리기, 화면 흔들림 |
| JUMP!! | 74%+ | 킥이 들어올 때마다 점프 (저음이 셀수록 높이 뜀) |

모든 단계에서 공통으로:
- 부스트가 커질수록 캐릭터가 조금씩 커집니다.
- 킥이 들어올 때마다 캐릭터가 눌렸다 펴지고 바닥에 충격파가 퍼집니다.

## 노브

| 노브 | 범위 | 설명 |
|---|---|---|
| BOOST | 0–18 dB | 로우셸프 부스트 양 |
| FREQ | 30–250 Hz | 부스트 기준 주파수 |
| DRIVE | 0–100% | 저역에만 새츄레이션을 걸어 배음을 만듦 (작은 스피커에서도 베이스가 잘 들림) |
| OUTPUT | −24 – +12 dB | 출력 볼륨 |
| MIX | 0–100% | 원음과 처리음의 비율 |

> 부스트를 크게 하면 출력이 클리핑될 수 있습니다. 이때는 OUTPUT을 내려 주세요.

## 빌드 방법

### A. 컴퓨터 없이 GitHub로 빌드 (가장 쉬움)
1. GitHub에 새 저장소를 만들고 이 폴더 전체를 올립니다.
2. **Actions** 탭에서 `Build Bass Chef VST3` 실행이 끝날 때까지 기다립니다 (약 10분).
3. 실행 결과 하단 **Artifacts**에서 `BassChef-Windows` 또는 `BassChef-macOS`를 다운로드합니다.

### B. 내 컴퓨터에서 빌드
필요한 것: CMake 3.22 이상, Git, 그리고 C++ 컴파일러
(Windows는 Visual Studio 2022의 "C++를 사용한 데스크톱 개발", macOS는 Xcode).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE는 처음 빌드할 때 자동으로 다운로드됩니다.
빌드 결과는 `build/BassChef_artefacts/Release/VST3/Bass Chef.vst3`에 생깁니다.
`Standalone` 폴더에는 DAW 없이 바로 실행해 볼 수 있는 앱도 함께 만들어집니다.

## 설치

`Bass Chef.vst3`를 아래 폴더에 복사한 뒤 DAW에서 플러그인을 다시 스캔하세요.

- **Windows**: `C:\Program Files\Common Files\VST3\`
- **macOS**: `~/Library/Audio/Plug-Ins/VST3/`

macOS에서 "손상된 파일" 경고가 뜨면 터미널에서 아래 명령을 실행하세요.
```bash
xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Bass Chef.vst3"
```

## 스프라이트 교체하기

`assets/` 폴더의 PNG 파일은 모두 가로로 이어 붙인 192×192px 프레임 스트립입니다.

| 파일 | 단계 | 프레임 수 |
|---|---|---|
| `idle.png` | CHILL | 6 |
| `walk.png` | STROLL | 6 |
| `stir.png` | COOKING | 6 |
| `run.png` | RUSH! | 6 |
| `jump.png` | JUMP!! | 3 (웅크림, 서기, 공중) |

같은 형식으로 파일을 바꾸면 다른 캐릭터나 동작으로 교체할 수 있습니다. 프레임 수는 자동으로 인식됩니다.

## 파일 구조
```
Source/PluginProcessor.*  오디오 처리 (로우셸프, 드라이브, 저역 레벨 측정)
Source/ChefView.*         캐릭터 애니메이션 (단계 전환, 점프, 충격파)
Source/PluginEditor.*     화면 구성과 노브
assets/                   스프라이트
```

JUCE 라이선스: 개인 사용이나 GPL 공개는 무료입니다. 상업적으로 배포하려면 JUCE 라이선스 조건을 확인하세요.
