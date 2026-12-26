# CrossTwins

**한국어 독서 환경에 중점을 둔 CrossPoint Reader 기반 전자책 리더 펌웨어**

CrossTwins는 오픈소스 전자책 리더 펌웨어인 CrossPoint Reader를 기반으로 한국어 사용자 환경, EPUB 조판, 독서 편의 기능 및 사용자 인터페이스를 개선하는 프로젝트입니다.

CrossPoint Reader의 기본 기능과 설계 방향을 존중하면서 한국어 독서 환경에 필요한 기능을 추가하고, 지속적으로 업스트림의 변경사항을 반영하고 있습니다.

## 최신 릴리스

**CrossTwins 2.1.0 Stable**

이 소스는 공식 CrossTwins 2.1.0을 기반으로 CrossPoint develop `a7821a29`를 통합한 **2.1.0-rev.1 후보**입니다. 공개 펌웨어는 위 정식 릴리스에서 받을 수 있습니다.

최신 펌웨어와 상세 변경사항은 GitHub Releases에서 확인하실 수 있습니다.

https://github.com/meat-holic/CrossTwins/releases/latest

## 공식 지원 기기

CrossTwins는 다음 기기를 대상으로 공식 펌웨어를 배포합니다.

| 제조사 | 기기 | 프로세서 | 펌웨어 구분 |
|---|---|---|---|
| Xteink | X3 | ESP32-C3 | x3-x4 |
| Xteink | X4 | ESP32-C3 | x3-x4 |
| Xteink | X4 Pro | ESP32-S3 | x4pro |
| Xteink | X4 Classic (X4C) | ESP32-S3 | x4c |
| Seeed Studio | reTerminal Sticky | ESP32-S3 | sticky |
| M5Stack | PaperMono | ESP32-S3 | papermono |

X3와 X4는 동일한 펌웨어를 사용합니다.

공식 배포 대상은 CrossTwins에서 펌웨어 바이너리를 제공하는 기기를 의미합니다. 모든 기기에서 동일한 수준의 실기기 검증이 이루어졌음을 의미하지는 않습니다.

CrossPoint Reader에서 지원하는 다른 기기는 CrossTwins의 공식 배포 대상에 포함되지 않을 수 있습니다.

## 주요 기능

### 한국어 독서 환경

- 한국어 및 영어 사용자 인터페이스
- Pretendard 기반 UI 글꼴
- 한국어 및 CJK 문자 렌더링
- SD 카드 사용자 글꼴 지원
- EPUB 문단 첫 줄 들여쓰기 설정
- 긴 도서 제목의 여러 줄 표시
- 숫자가 포함된 파일명의 자연 정렬
- 다음 도서로 이동하는 연속 독서 기능

### EPUB 조판 및 독서 기능

CrossPoint Reader의 EPUB 렌더링 엔진과 독서 기능을 기반으로 합니다.

- EPUB 2/3 지원
- EPUB 내장 스타일 및 글꼴 지원
- 사용자 글꼴, 글자 크기, 줄 간격 및 여백 설정
- 문단 들여쓰기 설정
- 문단 가로여백 설정
- 이미지 및 표 렌더링
- 목차 및 챕터 이동
- 각주 탐색
- 북마크 및 클리핑
- StarDict 사전
- 자동 페이지 넘김
- 화면 방향 설정
- KOReader 독서 진행도 동기화

일부 기능은 기기의 하드웨어 구성에 따라 지원 범위가 다를 수 있습니다.

### 리더 메모리 모니터링

독서 화면의 상태바를 통해 실시간 힙 메모리 상태를 확인할 수 있는 기능을 제공합니다.

독서 중 메모리 가용량의 변화와 장시간 사용에 따른 메모리 상태를 확인할 수 있으며, 펌웨어의 안정성 및 EPUB 렌더링 관련 문제를 분석하는 데 활용할 수 있습니다.

메모리 모니터링은 설정 > 리더 > 상태 표시줄 설정의 **제목** 옵션을 통해 활성화할 수 있습니다.

### 독서 보조 기능

독서 중 시선 이동과 읽고 있는 위치를 쉽게 파악할 수 있도록 보조 기능을 제공합니다.

<img width="528" height="792" alt="x3-screen5" src="https://github.com/user-attachments/assets/c9bad605-5ab2-4d4f-9600-446dd6d939d4" />


- **포커스 리딩 (Focus Reading):** 한국어 어절 구조에 맞춰 어절 앞부분을 굵게 강조하여 시선 이동과 본문 인식을 보조합니다. 6단계의 강조 강도를 제공하며 EPUB과 TXT를 지원합니다. 

<img width="528" height="792" alt="x3-screen6" src="https://github.com/user-attachments/assets/db39f276-74bd-4d05-bfe7-25c974761fe8" />


- **독서 가이드라인:** 본문에 가이드선을 표시합니다. 얇은·굵은 실선, 점선·파선 및 표시 위치를 선택할 수 있습니다.

<img width="528" height="792" alt="x3-screen7" src="https://github.com/user-attachments/assets/267efb84-acbc-4790-8375-8f11256f3008" />

  
- **줄 짚어 읽기:** 현재 읽고 있는 줄을 표시하고 물리 버튼을 이용해 읽기 위치를 이동할 수 있습니다.
- **Assist 설정:** 독서 보조 기능을 별도의 설정 영역에서 관리할 수 있습니다.

독서 보조 기능은 사용자의 필요에 따라 활성화하거나 비활성화할 수 있습니다.

### 본문 행 채우기 (Fill Text Rows)

페이지 하단의 여백을 효율적으로 활용하여 한 페이지에 더 많은 본문을 표시할 수 있는 기능입니다.

업스트림 CrossPoint의 하단 여백 확보 정책과 달리, CrossTwins에서는 사용자가 본문 표시 밀도를 선택할 수 있도록 옵션을 제공합니다.

- **OFF:** 업스트림의 기본 하단 여백 정책을 유지합니다.
- **ON:** 페이지 하단의 여유 공간을 활용하여 추가 본문 행을 표시할 수 있도록 합니다.

작은 글꼴이나 좁은 행간을 사용하는 독서 환경에서 화면 공간을 더욱 효율적으로 활용할 수 있습니다.
실제로 추가되는 본문 행 수는 글꼴 크기, 행간, 화면 여백 및 상태 표시줄 설정에 따라 달라질 수 있습니다.

## 사용자 인터페이스 및 테마

CrossTwins는 전자잉크 디스플레이의 특성과 물리 버튼 조작 환경을 고려한 다양한 테마를 제공합니다.

### Lyra

도서 표지와 최근 읽은 책을 중심으로 구성된 사용자 인터페이스입니다.

최근 읽은 도서의 독서 진행도를 확인할 수 있습니다.

### 갈래목 (Gallaemok DOS)
<img width="480" height="800" alt="x4-screen8" src="https://github.com/user-attachments/assets/3c26e18c-619b-4178-99ca-826258c675cf" />


DOS 환경을 모티브로 제작한 텍스트 중심 테마입니다.

- 레트로 컴퓨터 스타일의 인터페이스
- 시스템 정보 패널
- 가용 힙 메모리 및 최대 연속 할당 가능 메모리 표시
- CPU 클럭 및 가동 시간 표시
- 지원 기기의 내부 SoC 온도 표시

### Minimal
<img width="528" height="792" alt="x3-screen3" src="https://github.com/user-attachments/assets/a5db3472-70c4-4b3a-9d9c-82b389b1a460" />

간결한 화면 구성과 배경 이미지 활용을 중심으로 제작한 테마입니다.

배경 이미지 캐시를 이용해 반복적인 화면 갱신 과정에서 불필요한 이미지 처리 작업을 줄입니다.

### Windows 3.1
<img width="528" height="792" alt="x3-screen4" src="https://github.com/user-attachments/assets/adcfaad7-14d2-43d8-8114-cb5cd470470b" />

Windows 3.1의 프로그램 관리자와 고전적인 데스크톱 환경을 모티브로 제작한 테마입니다.

- 독립된 최근 읽은 책 및 프로그램 관리자 창
- 고전적인 제목 표시줄과 창 테두리
- 레트로 스타일의 아이콘과 메뉴
- 파일 탐색기, 서재, 설정 및 대화상자에 적용된 테마 디자인

마우스 커서와 휴지통 등의 요소는 테마의 시각적 장식이며, 실제 마우스 조작이나 데스크톱 운영체제 기능을 제공하지 않습니다.

## 지원 파일 형식

| 형식 | 용도 |
|---|---|
| EPUB | 전자책 |
| XTC / XTCH | 전자잉크 디스플레이용 전자책 |
| TXT | 일반 텍스트 문서 |
| MD | Markdown 문서 |
| BMP / PNG | 이미지 및 슬라이드쇼 |

파일의 구성과 기기의 메모리 및 하드웨어 특성에 따라 지원 범위가 달라질 수 있습니다.

## 연결 및 편의 기능

- Wi-Fi 연결
- 웹 인터페이스를 통한 파일 관리
- OTA 펌웨어 업데이트
- SD 카드를 이용한 펌웨어 업데이트
- OPDS 도서 탐색
- Bluetooth 페이지 터너 및 버튼 매핑
- 지원 기기의 기울기 기반 페이지 넘김
- 지원 기기의 터치 조작
- 화면 캡처

## 추가 글꼴

CrossTwins에서는 SD 카드에 저장된 CPFont 형식의 글꼴을 본문 및 시스템 UI 글꼴로 사용할 수 있습니다. 기존 릴리스에서 별도로 배포한 글꼴도 선택적으로 설치할 수 있습니다.

| 글꼴 | 설명 | 라이선스 |링크|
|---|---|---|---|
| 리디바탕 (RIDIBatang) | 전자책 독서에 적합한 본문용 글꼴, 포커스 리딩 지원 | SIL OFL 1.1 | [RIDIBatang_CJK_Synthetic_Bold_cpfont_v4.zip](https://github.com/user-attachments/files/36603897/RIDIBatang_CJK_Synthetic_Bold_cpfont_v4.zip) |
| 삼국지3글꼴 (Sam3KRFont) | 갈래목 등 레트로 테마와 어울리는 도트 스타일 UI 글꼴 | MIT |[Sam3KRFont-CPFont.zip](https://github.com/user-attachments/files/36603918/Sam3KRFont-CPFont.zip)|


### 설치 방법

1. 릴리스에 첨부된 글꼴 패키지를 다운로드합니다.
2. 압축을 해제하고 SD 카드의 `/.fonts/` 경로에 설치합니다.
3. 설정에서 본문 글꼴 또는 시스템 UI 글꼴을 선택합니다.

본문 글꼴과 시스템 UI 글꼴은 독립적으로 설정할 수 있습니다.

각 글꼴의 저작권은 원본 제작자에게 있으며, 배포 패키지에 포함된 라이선스를 따릅니다.


## 펌웨어 설치 및 업데이트

1. GitHub Releases에서 최신 릴리스를 확인합니다.
2. 사용 중인 기기에 해당하는 펌웨어를 다운로드합니다.
3. 기존 SD 카드의 사용자 데이터를 백업합니다.
4. 기기에서 지원하는 펌웨어 설치 또는 업데이트 방법을 이용합니다.
5. 업데이트 후 기기의 버전 정보와 기존 독서 데이터를 확인합니다.

기존 CrossTwins 사용자는 지원되는 OTA 업데이트 기능을 이용할 수 있습니다.

다른 기기용 펌웨어를 설치하지 않도록 주의해 주세요.

## 사용자 데이터 및 호환성

CrossTwins는 정상적인 전방 업데이트 과정에서 기존 독서 데이터와 사용자 설정을 유지하는 것을 목표로 합니다.

다만 다음 사항에 유의해 주세요.

- 업데이트 과정에서 EPUB 캐시가 재생성될 수 있습니다.
- 캐시 재생성으로 인해 업데이트 후 처음 책을 열 때 시간이 더 걸릴 수 있습니다.
- EPUB 파일의 크기 또는 수정 시간이 변경되면 기존 독서 진행도에 접근하지 못할 수 있습니다.
- 이전 버전으로의 다운그레이드 및 재업그레이드 과정에서 데이터 병합을 보장하지 않습니다.
- CrossPoint Reader 및 다른 포크와의 사용자 데이터 호환성을 보장하지 않습니다.

펌웨어 업데이트 전 SD 카드의 전체 데이터를 백업하는 것을 권장합니다.

현재 공식 배포 펌웨어에서는 Readium LCP 보호 도서의 신규 기기 등록이 지원되지 않습니다. 일반적인 DRM-free 도서 이용에는 이 제한이 적용되지 않습니다.

## 개발 방향

CrossTwins는 다음 원칙을 바탕으로 개발합니다.

- 한국어 독서 환경 개선
- 전자잉크 디스플레이에 적합한 사용자 인터페이스
- 제한된 하드웨어 자원을 고려한 구현
- 기존 독서 기능 및 사용자 데이터의 안정성
- CrossPoint Reader 업스트림과의 지속적인 호환성 유지
- 불필요한 코드 변경을 최소화하는 개발 방식
- UI/UX 개선

CrossTwins는 CrossPoint Reader를 대체하는 별도의 플랫폼이 아니라, 한국어 독서 환경에 중점을 둔 파생 프로젝트입니다.

## 버그 제보 및 기능 제안

버그 제보와 기능 제안은 GitHub Issues를 이용해 주세요.

https://github.com/meat-holic/CrossTwins/issues

버그 제보 시 다음 정보를 함께 제공해 주시면 문제 확인에 도움이 됩니다.

- 사용 중인 기기
- CrossTwins 펌웨어 버전
- 문제 발생 상황 및 재현 방법
- 관련 설정
- 가능한 경우 화면 사진 또는 로그

CrossTwins에서만 발생하는 문제는 CrossTwins 저장소에 제보해 주세요.

## 업스트림 프로젝트

CrossTwins는 다음 오픈소스 프로젝트를 기반으로 개발됩니다.

- **CrossPoint Reader**  
  https://github.com/crosspoint-reader/crosspoint-reader

- **Free-Ink SDK**  
  https://github.com/Free-Ink/freeink-sdk

CrossPoint Reader와 Free-Ink SDK의 개발자 및 모든 기여자에게 감사드립니다.

CrossPoint Reader의 개발을 후원하고 싶으신 분은 다음 페이지를 이용하실 수 있습니다.

https://app.royalty.dev/crosspoint-reader/crosspoint-reader

## 소스 빌드와 저장 데이터

Metalio E-Ink 4, EEGO A4, Picco, OnePage 및 Waveshare 개발용 보드 프로필은 소스 빌드용입니다. 공개 펌웨어와 기기별 검증 범위는 릴리스 노트를 기준으로 확인해 주세요.

SD 카드의 `/.crosspoint`에는 설정, 읽던 위치, 북마크 및 클리핑이 저장됩니다. 캐시 정리는 리더 설정에서 실행하고, 폴더 전체를 삭제하기 전에는 사용자 데이터를 백업해 주세요. [파일 형식](docs/file-formats.md)과 [기여 안내](docs/contributing/README.md)를 참고할 수 있습니다.

## 라이선스

CrossTwins는 CrossPoint Reader의 라이선스 정책을 따릅니다.

기본 소스 코드는 MIT 라이선스를 따르며, 별도의 라이선스가 적용되는 서드파티 라이브러리, 글꼴, 아이콘 및 기타 리소스는 각각의 라이선스 조건을 따릅니다.

자세한 내용은 저장소 및 공식 릴리스에 포함된 LICENSE 파일을 확인해 주세요.
