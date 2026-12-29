#ifndef FORTUNE_DATA_H
#define FORTUNE_DATA_H

#include "fortune.h"

namespace fortune_data {

constexpr LuckyColor kRed{"đỏ", 0xFF0000};
constexpr LuckyColor kOrange{"cam", 0xFF6000};
constexpr LuckyColor kYellow{"vàng", 0xFFB000};
constexpr LuckyColor kGreen{"xanh lá", 0x00FF30};
constexpr LuckyColor kBlue{"xanh dương", 0x0050FF};
constexpr LuckyColor kPurple{"tím", 0x9000FF};
constexpr LuckyColor kPink{"hồng", 0xFF3080};
constexpr LuckyColor kWhite{"trắng", 0xFFFFFF};

// An id is stored on the cat, so never reuse or renumber one. With the colour line in front, a
// text must fit in two lines of the 320 px display.
constexpr Fortune kFortunes[] = {
    {1, "Vạn sự như ý, mọi việc hanh thông", kRed, 8},
    {2, "Cười một cái, may mắn tới liền", kYellow, 6},
    {3, "Hôm nay hợp để bắt đầu điều mới", kGreen, 3},
    {4, "Tâm an thì việc gì cũng nhẹ", kBlue, 7},
    {5, "Có người đang nghĩ tốt về bạn đó", kPink, 2},
    {6, "Năng lượng đầy ắp, cứ thế mà tiến", kOrange, 9},
    {7, "Một ý tưởng hay sắp ghé thăm bạn", kPurple, 5},
    {8, "Đi chậm một chút, thấy nhiều niềm vui", kWhite, 1},
    {9, "Cố gắng hôm nay, quả ngọt ngày mai", kRed, 6},
    {10, "Tài lộc thích người chăm chỉ", kYellow, 8},
    {11, "Uống đủ nước, sức khỏe là vàng", kGreen, 4},
    {12, "Bình tĩnh nhé, đâu rồi sẽ vào đó", kBlue, 2},
    {13, "Một lời khen sẽ làm sáng cả ngày", kPink, 9},
    {14, "Bữa ngon đang chờ bạn phía trước", kOrange, 3},
    {15, "Tin vào mình, bạn làm được mà", kPurple, 7},
    {16, "Gọn bàn làm việc, nhẹ cả đầu óc", kWhite, 5},
    {17, "Dũng cảm một chút, cửa sẽ mở", kRed, 1},
    {18, "Nắng lên rồi, vận may cũng lên theo", kYellow, 9},
    {19, "Gieo việc tốt, gặt niềm vui", kGreen, 6},
    {20, "Mọi chuyện suôn sẻ như nước chảy", kBlue, 8},
    {21, "Hôm nay hãy dịu dàng với chính mình", kPink, 4},
    {22, "Gặp đúng người, nói đúng lời", kOrange, 7},
    {23, "Điều bạn chờ đang trên đường tới", kPurple, 2},
    {24, "Ngủ sớm tối nay, mai càng tươi tắn", kWhite, 3},
    {25, "Nhiệt tình của bạn lan tới mọi người", kRed, 5},
    {26, "Tiết kiệm hôm nay, thảnh thơi ngày sau", kYellow, 1},
    {27, "Cây lớn từ mầm nhỏ, cứ kiên trì", kGreen, 8},
    {28, "Hít thở sâu, việc khó hóa dễ", kBlue, 6},
    {29, "Gọi về nhà một cuộc, vui cả đôi bên", kPink, 3},
    {30, "Niềm vui nhỏ sẽ gõ cửa bất ngờ", kOrange, 2},
    {31, "Học một điều mới, mở thêm lối đi", kPurple, 9},
    {32, "Thật thà là lá bùa may mắn nhất", kWhite, 7},
    {33, "Hôm nay bạn tỏa sáng hơn bạn nghĩ", kRed, 4},
    {34, "Việc cũ hanh thông, việc mới thuận lợi", kYellow, 3},
    {35, "Đi dạo một vòng, ý hay tự đến", kGreen, 1},
    {36, "Kiên nhẫn thêm chút nữa là tới đích", kBlue, 5},
    {37, "Yêu thương cho đi sẽ quay trở lại", kPink, 8},
    {38, "Bạn đồng hành tốt đang ở quanh đây", kOrange, 6},
    {39, "Trực giác hôm nay rất đáng tin", kPurple, 4},
    {40, "Buông bớt lo âu, lòng thêm nhẹ nhàng", kWhite, 9},
    {41, "Khởi đầu thuận lợi, kết thúc tốt đẹp", kRed, 2},
    {42, "Làm việc hết mình, chơi cũng hết mình", kYellow, 5},
    {43, "Sức khỏe dồi dào, tinh thần phơi phới", kGreen, 7},
    {44, "Một tin vui đang tìm đường đến bạn", kBlue, 3},
    {45, "Nụ cười của bạn là phép màu", kPink, 1},
    {46, "Việc khó hôm qua, hôm nay hóa nhỏ", kOrange, 8},
    {47, "Sáng tạo lên, mèo ủng hộ bạn", kPurple, 6},
    {48, "Nói lời cảm ơn, nhận thêm niềm vui", kWhite, 4},
    {49, "Quyết tâm cao, núi nào cũng vượt", kRed, 9},
    {50, "Của ít lòng nhiều, phúc lộc bền lâu", kYellow, 2},
    {51, "Nghỉ mười phút, làm việc gấp đôi", kGreen, 5},
    {52, "Trời xanh, mây trắng, lòng thảnh thơi", kBlue, 1},
    {53, "Gia đình êm ấm là lộc lớn nhất", kPink, 7},
    {54, "Cơ hội thích người sẵn sàng", kOrange, 4},
    {55, "Bất ngờ dễ thương đang chờ bạn", kPurple, 8},
    {56, "Mỗi bước nhỏ đều đáng tự hào", kWhite, 6},
    {57, "Hôm nay hợp nói điều bạn ấp ủ", kRed, 3},
    {58, "Chăm chút việc nhỏ, việc lớn tự thành", kYellow, 7},
    {59, "Bạn bè quý mến, đồng nghiệp tin yêu", kGreen, 2},
    {60, "Mèo vẫy tay, chúc bạn một ngày an lành", kBlue, 9},
};

}  // namespace fortune_data

#endif  // FORTUNE_DATA_H
