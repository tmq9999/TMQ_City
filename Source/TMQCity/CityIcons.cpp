#include "CityIcons.h"
#include "GameFramework/HUD.h"

namespace TMQ
{
namespace
{
// The artwork uses a 32-unit grid. Curves and tapered faces use horizontal
// spans, so all the fills share the HUD's white texture and require no assets.
struct FIconBrush
{
    AHUD* Target;
    float Left, Top, Scale;

    static FLinearColor Ink(uint32 RGB)
    {
        return FLinearColor::FromSRGBColor(FColor(uint8(RGB >> 16), uint8(RGB >> 8), uint8(RGB), 255));
    }

    void Box(float X, float Y, float W, float H, uint32 RGB) const
    {
        const float X0 = FMath::RoundToFloat(Left + X * Scale);
        const float Y0 = FMath::RoundToFloat(Top + Y * Scale);
        const float X1 = FMath::RoundToFloat(Left + (X + W) * Scale);
        const float Y1 = FMath::RoundToFloat(Top + (Y + H) * Scale);
        Target->DrawRect(Ink(RGB), X0, Y0, FMath::Max(1.f, X1 - X0), FMath::Max(1.f, Y1 - Y0));
    }

    void Stroke(float X0, float Y0, float X1, float Y1, float Width, uint32 RGB) const
    {
        Target->DrawLine(Left + X0 * Scale, Top + Y0 * Scale, Left + X1 * Scale, Top + Y1 * Scale,
            Ink(RGB), FMath::Max(1.f, Width * Scale));
    }

    template<class TSpan>
    void Rows(float Y0, float Y1, uint32 RGB, TSpan Span) const
    {
        const int32 First = FMath::RoundToInt(Top + Y0 * Scale);
        const int32 Last = FMath::Max(First + 1, FMath::RoundToInt(Top + Y1 * Scale));
        const FLinearColor Color = Ink(RGB);
        int32 Begin = First, PrevA = 0, PrevB = 0;
        for (int32 Row = First; Row < Last; ++Row)
        {
            const float T = (float(Row - First) + .5f) / float(Last - First);
            float X0 = 0, X1 = 0;
            Span(T, X0, X1);
            const int32 A = FMath::RoundToInt(Left + X0 * Scale);
            const int32 B = FMath::Max(A + 1, FMath::RoundToInt(Left + X1 * Scale));
            if (Row != First && (A != PrevA || B != PrevB))
            {
                Target->DrawRect(Color, float(PrevA), float(Begin), float(PrevB - PrevA), float(Row - Begin));
                Begin = Row;
            }
            PrevA = A;
            PrevB = B;
        }
        Target->DrawRect(Color, float(PrevA), float(Begin), float(PrevB - PrevA), float(Last - Begin));
    }

    // Top and bottom horizontal edges, in left-to-right order.
    void Face(float Y0, float Y1, float A0, float B0, float A1, float B1, uint32 RGB) const
    {
        Rows(Y0, Y1, RGB, [=](float T, float& A, float& B)
        {
            A = A0 + (A1 - A0) * T;
            B = B0 + (B1 - B0) * T;
        });
    }

    void Oval(float X, float Y, float RX, float RY, uint32 RGB) const
    {
        Rows(Y - RY, Y + RY, RGB, [=](float T, float& A, float& B)
        {
            const float D = 2.f * T - 1.f;
            const float HalfWidth = RX * FMath::Sqrt(1.f - D * D);
            A = X - HalfWidth;
            B = X + HalfWidth;
        });
    }
};

void Castle(const FIconBrush& P)
{
    P.Face(23, 30, 4, 28, 16, 16, 0xBA7938);
    P.Face(22, 28, 4, 28, 16, 16, 0xFFCB66);
    P.Box(10, 6, 12, 18, 0xEDAD4D);
    P.Box(10, 6, 8, 16, 0xFFDA82);
    for (float X : {10.f, 14.5f, 19.f}) P.Box(X, 2, 3, 5, 0xFFE39B);
    P.Box(10, 7, 12, 1.5f, 0xC48B42);
    P.Box(15, 10, 2, 4, 0x79562F);
    for (float X : {3.f, 21.f})
    {
        P.Box(X, 12, 8, 11, 0xC88940);
        P.Box(X, 12, 6, 11, 0xF6BC59);
        P.Box(X, 9, 3, 4, 0xFFDB80);
        P.Box(X + 5, 9, 3, 4, 0xFFDB80);
        P.Box(X, 12, 8, 2, 0xFFE19A);
        P.Box(X + 3, 16, 2, 4, 0x744A2F);
    }
    P.Oval(16, 20, 4, 4, 0x936338);
    P.Box(12, 20, 8, 5, 0x936338);
    P.Oval(16, 21, 2.6f, 3, 0x183447);
    P.Box(13.5f, 21, 5, 5, 0x183447);
}

void Coins(const FIconBrush& P)
{
    for (float Y : {21.f, 16.f, 11.f})
    {
        P.Oval(12, Y + 3, 10, 4, 0x955322);
        P.Box(2, Y, 20, 3, 0xD28A2A);
        P.Box(5, Y, 3, 4, 0xF7BD42);
        P.Oval(12, Y, 10, 4, 0xFFE284);
        P.Oval(12, Y, 7, 2, 0xEEAD37);
    }
    P.Oval(21, 20, 9.5f, 10, 0xA86121);
    P.Oval(21, 19, 9.5f, 9.5f, 0xFFDD77);
    P.Oval(21, 19, 7, 7, 0xE7962B);
    P.Oval(21, 20, 6.5f, 6, 0xF5B736);
    P.Face(14, 19, 21, 21, 17, 25, 0xFFF5BE);
    P.Face(19, 24, 17, 25, 21, 21, 0xFFF5BE);
}

void Citizens(const FIconBrush& P)
{
    for (float X : {8.f, 24.f})
    {
        P.Oval(X, 11, 4, 4.5f, 0x6FAEE6);
        P.Oval(X, 22, 7, 6, 0x397BC1);
        P.Box(X - 7, 21, 14, 4, 0x397BC1);
    }
    P.Oval(16, 10, 6.5f, 7, 0x254D77);
    P.Oval(16, 9, 5.5f, 6, 0xB6E4FF);
    P.Oval(16, 24, 9.5f, 8, 0x254D77);
    P.Oval(16, 24, 8, 7, 0x68B9FF);
    P.Box(8, 24, 16, 4, 0x68B9FF);
    P.Face(17, 22, 12, 20, 16, 16, 0xD9F2FF);
}

void Smile(const FIconBrush& P)
{
    P.Oval(16, 17, 14, 14, 0x268C7B);
    P.Oval(16, 15.5f, 14, 13.5f, 0x6DE3B0);
    P.Oval(16, 18.5f, 7.5f, 6, 0x114B48);
    P.Box(8, 12, 16, 6.5f, 0x6DE3B0);
    P.Oval(11, 13, 1.8f, 2.4f, 0x114B48);
    P.Oval(21, 13, 1.8f, 2.4f, 0x114B48);
    P.Oval(16, 22.5f, 3.5f, 1.3f, 0xF9A797);
    P.Stroke(7, 9, 11, 6, 1.5f, 0xBAF9D9);
}

void Lightning(const FIconBrush& P)
{
    P.Face(2, 18, 16, 26, 5, 15, 0xFFDD6F);
    P.Face(13, 18, 9, 27, 5, 22, 0xFFDD6F);
    P.Face(18, 31, 14, 22, 9, 9, 0xF6AE32);
    P.Face(13, 18, 17, 27, 14, 22, 0xF6AE32);
    P.Face(2, 13, 16, 20, 8.5f, 12, 0xFFF3AE);
}

void WaterDrop(const FIconBrush& P)
{
    P.Oval(16, 20, 11, 11, 0x218ACE);
    P.Face(1, 17, 16, 16, 5.5f, 26.5f, 0x46CCFA);
    P.Oval(15, 19, 10, 9, 0x46CCFA);
    P.Face(2, 17, 16, 16, 6, 13, 0x89EAFF);
    P.Stroke(9, 19, 10, 23, 2, 0xDBFAFF);
    P.Stroke(10, 23, 13, 25, 2, 0xDBFAFF);
}

void Shield(const FIconBrush& P)
{
    P.Face(2, 6, 16, 16, 3, 29, 0xFFE3A2);
    P.Face(6, 19, 3, 29, 5, 27, 0xFFCF70);
    P.Face(19, 31, 5, 27, 16, 16, 0xE4A548);
    P.Face(5, 8, 16, 16, 6, 26, 0x348D88);
    P.Face(8, 18, 6, 26, 7.5f, 24.5f, 0x348D88);
    P.Face(18, 27, 7.5f, 24.5f, 16, 16, 0x348D88);
    P.Face(8, 18, 16, 26, 16, 24.5f, 0x166063);
    P.Face(18, 27, 16, 24.5f, 16, 16, 0x166063);
    P.Face(8, 12, 16, 16, 14, 18, 0xFFF1CB);
    P.Box(14, 12, 4, 6, 0xFFF1CB);
    P.Box(11, 17, 10, 2, 0xFFD071);
    P.Box(15, 19, 2, 4, 0xFFD071);
}

void Avenue(const FIconBrush& P)
{
    P.Face(3, 30, 18, 30, 1, 22, 0x38475E);
    P.Face(3, 28, 18, 30, 1, 22, 0xB6C7CF);
    P.Face(3, 28, 19, 29, 3, 20, 0x51647B);
    P.Face(3, 28, 24, 29, 11.5f, 20, 0x42556E);
    P.Face(4, 8, 23, 24.5f, 21, 22.5f, 0xFFF0A8);
    P.Face(11, 16, 19, 21, 16.5f, 18.5f, 0xFFF0A8);
    P.Face(20, 27, 14.5f, 17, 11, 13.5f, 0xFFF0A8);
}

void Home(const FIconBrush& P)
{
    P.Box(21, 5, 5, 11, 0xB66850);
    P.Box(20, 4, 7, 2, 0xFFAF7E);
    P.Box(5, 14, 22, 14, 0xD0A38A);
    P.Box(5, 14, 18, 13, 0xFFE3B8);
    P.Face(6, 16, 15, 15, 4, 26, 0xFFE3B8);
    P.Face(3, 16, 14, 17, 1, 31, 0xB7463F);
    P.Face(3, 14, 14, 17, 2.5f, 29, 0xF17458);
    P.Face(7, 16, 15, 15, 6, 24, 0xFFE3B8);
    P.Box(9, 18, 6, 10, 0x885445);
    P.Box(17, 17, 6, 7, 0xFFF9E3);
    P.Box(18, 18, 4, 5, 0x549EC1);
    P.Box(18, 18, 4, 2, 0x357499);
    P.Box(4, 27, 24, 2, 0x9A725E);
    P.Oval(26, 26, 4, 3, 0x529E6E);
    P.Oval(24, 25, 2.5f, 2, 0x92CE78);
}

void Storefront(const FIconBrush& P)
{
    P.Box(4, 7, 24, 22, 0x31739E);
    P.Box(5, 13, 21, 14, 0xF8E7C6);
    P.Box(7, 17, 10, 8, 0x569AC2);
    P.Face(17, 25, 12, 16, 7, 11, 0x88D8EA);
    P.Box(19, 17, 5, 11, 0x205478);
    P.Box(20, 18, 3, 6, 0x70BCD9);
    P.Box(4, 4, 24, 5, 0x408ED5);
    P.Box(4, 4, 24, 1.5f, 0x8BDCF5);
    P.Box(10, 6, 12, 1.5f, 0xFFF4D2);
    for (int32 I = 0; I < 7; ++I)
    {
        const float X = 2.f + 4.f * float(I);
        const float Ridge = 5.5f + 3.f * float(I);
        P.Face(9, 14, Ridge, Ridge + 3, X, X + 4, I % 2 ? 0xFFF4D8 : 0x5ABAF0);
        P.Oval(X + 2, 14, 2, 2.5f, I % 2 ? 0xEBCDA4 : 0x2875B3);
    }
    P.Box(3, 28, 26, 2, 0xADBFCC);
}

void Industrial(const FIconBrush& P)
{
    for (float X : {16.f, 24.f})
    {
        const float Y = X == 16.f ? 6.f : 2.f;
        P.Box(X, Y, 5, 19, 0xBC5944);
        P.Box(X, Y, 3, 18, 0xEE8861);
        P.Box(X, Y + 3, 5, 3, 0xFFE6BC);
        P.Box(X, Y + 9, 5, 3, 0xFFE6BC);
        P.Box(X - .5f, Y, 6, 1.5f, 0xEDB982);
    }
    P.Box(2, 17, 28, 12, 0x768EA4);
    for (float X : {2.f, 11.f, 20.f})
    {
        P.Face(11, 18, X + 9, X + 9, X, X + 9, 0xC7D6DB);
        P.Box(X, 18, 8, 9, 0x9BB1BC);
        P.Box(X + 1.5f, 20, 5, 5, 0x465D72);
        P.Box(X + 1.5f, 21, 5, 3, 0xFFD376);
    }
    P.Box(2, 27, 28, 2, 0x526A7D);
}

void Services(const FIconBrush& P)
{
    P.Box(12, 10, 17, 18, 0x3B96AD);
    P.Box(12, 10, 14, 18, 0x86D3D8);
    P.Box(11, 8, 19, 3, 0xDBEFDE);
    P.Box(18, 13, 4, 9, 0xF8FFF2);
    P.Box(15.5f, 15.5f, 9, 4, 0xF8FFF2);
    P.Box(17, 24, 6, 4, 0x326E8A);
    P.Box(2, 27, 28, 2, 0x6DAB78);
    P.Box(7, 17, 3, 11, 0xBD8555);
    P.Oval(9, 15, 7.5f, 7, 0x408E61);
    P.Oval(8, 10, 6, 7, 0x7CC976);
    P.Oval(6, 9, 3.5f, 4, 0xABDE84);
}

void Track(const FIconBrush& P, float X, float Y, float Width)
{
    P.Face(Y, Y + 8, X, X + Width, X + 4, X + Width - 4, 0x283949);
    P.Box(X, Y, Width, 2, 0xAEB9B1);
    for (int32 I = 0; I < 3; ++I)
    {
        const float Hub = X + 5 + (Width - 10) * .5f * float(I);
        P.Oval(Hub, Y + 4, 3, 3, 0x899993);
        P.Oval(Hub, Y + 4, 1.5f, 1.5f, 0x394D54);
    }
    P.Box(X + 3, Y + 7, Width - 6, 1.5f, 0x82928F);
}

void Tank(const FIconBrush& P)
{
    Track(P, 2, 19, 26);
    P.Stroke(17, 13, 30, 8, 3, 0x97AF76);
    P.Stroke(27, 9, 31, 7.5f, 4, 0xD0D599);
    P.Box(10, 6, 6, 3, 0xC8CA88);
    P.Face(8, 15, 8, 17, 5, 22, 0x739060);
    P.Face(8, 13, 8, 17, 6, 19, 0xB5C57B);
    P.Face(15, 21, 5, 23, 1, 30, 0x7D965B);
    P.Face(15, 18, 5, 23, 3, 26, 0xB1BE76);
    P.Box(2, 20, 26, 1.5f, 0xD3CD93);
    P.Box(11, 10, 4, 2, 0x425955);
}

void Dozer(const FIconBrush& P)
{
    Track(P, 1, 20, 21);
    P.Box(5, 6, 12, 12, 0xEB9736);
    P.Box(7, 7, 8, 8, 0x305774);
    P.Face(8, 14, 8, 14, 8, 10, 0x7BC5D9);
    P.Box(4, 4, 14, 3, 0xFFD483);
    P.Box(19, 9, 2, 7, 0x909DA9);
    P.Box(2, 15, 21, 7, 0xDE7324);
    P.Box(2, 15, 21, 3, 0xFFB545);
    P.Box(16, 17, 5, 3, 0x844925);
    P.Stroke(15, 19, 29, 25, 3, 0xF7AF42);
    P.Face(14, 28, 24, 27, 26, 31, 0xFFA332);
    P.Box(25, 26, 6, 3, 0xF6DBAA);
    P.Oval(14, 19, 2, 2, 0xFFD68B);
}

void Banner(const FIconBrush& P)
{
    P.Box(5, 4, 2.5f, 25, 0xE4BE77);
    P.Oval(6, 3.5f, 2, 2, 0xFFDC85);
    P.Box(8, 5, 11, 13, 0xFFD66F);
    P.Face(5, 19, 17, 20, 17, 20, 0xD48A35);
    P.Face(8, 14, 19, 30, 19, 25, 0xF6B94E);
    P.Face(14, 21, 19, 25, 19, 30, 0xF6B94E);
    P.Face(18, 21, 16, 20, 19, 20, 0xA6642C);
    P.Box(8, 5, 9, 2, 0xFFEBAC);
    P.Box(2, 28, 9, 2, 0xB98544);
}
}

void DrawIcon(AHUD* Hud, const FString& Key, float CenterX, float CenterY, float Size)
{
    if (!Hud || Size <= 0.f) return;
    const FIconBrush P{Hud, CenterX - Size * .5f, CenterY - Size * .5f, Size / 32.f};
    if (Key == TEXT("town")) Castle(P);
    else if (Key == TEXT("cash")) Coins(P);
    else if (Key == TEXT("people")) Citizens(P);
    else if (Key == TEXT("happy")) Smile(P);
    else if (Key == TEXT("power")) Lightning(P);
    else if (Key == TEXT("water")) WaterDrop(P);
    else if (Key == TEXT("defense")) Shield(P);
    else if (Key == TEXT("road")) Avenue(P);
    else if (Key == TEXT("house")) Home(P);
    else if (Key == TEXT("shop")) Storefront(P);
    else if (Key == TEXT("factory")) Industrial(P);
    else if (Key == TEXT("civic")) Services(P);
    else if (Key == TEXT("military")) Tank(P);
    else if (Key == TEXT("remove")) Dozer(P);
    else if (Key == TEXT("flag")) Banner(P);
    else if (Key == TEXT("menu"))
    {
        for (float Y : {7.f, 14.5f, 22.f}) P.Box(4, Y, 24, 3, 0xE2EBF1);
    }
}
}
