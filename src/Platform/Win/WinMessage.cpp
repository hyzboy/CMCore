#include<hgl/platform/WinWindow.h>
#include<hgl/io/event/KeyboardEvent.h>
#include<hgl/io/event/MouseEvent.h>
#include<hgl/io/event/WindowEvent.h>
#include<hgl/io/event/PointerEvent.h>
#include<hgl/io/event/TouchEvent.h>
#include<hgl/io/event/GestureEvent.h>
#include<Windows.h>
#include<Windowsx.h>

#ifdef _DEBUG
#include<hgl/platform/PlatformLog.h>
#endif // _DEBUG

#if defined(WM_POINTERDOWN) && defined(GET_POINTERID_WPARAM) && defined(PT_POINTER)
#define HGL_HAS_WIN_POINTER_API 1
#else
#define HGL_HAS_WIN_POINTER_API 0
#endif

namespace hgl
{
    using namespace io;

    namespace
    {
        #define PROP_DPIISOLATION          L"PROP_ISOLATION"

        static KeyboardButton KeyConvert[256]{};
        static void (*WMProc[2048])(EventDispatcher *,uint32,uint32){};                 //消息处理队列

        static TOUCHINPUT WinTouchInputBuffer[MAX_TOUCH_POINTS]{};

        /**
         * Convert Windows TOUCH input data to TouchEvent
         * This function is marked as friend to access private members of TouchEvent
         */
        void UpdateTouchEventFromWindowsTouch_Windows(TouchEvent* touch_event, uint32 touch_count, TOUCHINPUT* touch_inputs)
        {
            if(!touch_event || !touch_inputs || touch_count == 0 || touch_count > MAX_TOUCH_POINTS)
                return;

            touch_event->SetTouchCount(touch_count);

            for(uint32 i = 0; i < touch_count; i++)
            {
                TouchPoint tp;
                tp.id = touch_inputs[i].dwID;
                tp.x = touch_inputs[i].x / 100;
                tp.y = touch_inputs[i].y / 100;
                tp.cx = touch_inputs[i].cxContact / 100;
                tp.cy = touch_inputs[i].cyContact / 100;
                tp.flags = touch_inputs[i].dwFlags;
                tp.mask = touch_inputs[i].dwMask;
                tp.time = touch_inputs[i].dwTime;

                touch_event->SetTouchPoint(i, tp);
            }
        }

        void InitKeyConvert()
        {
            int i;

            KeyConvert[VK_ESCAPE    ]=KeyboardButton::Esc;
            for(i=VK_F1;i<=VK_F12;i++)KeyConvert[i]=(KeyboardButton)(int(KeyboardButton::F1)+i-VK_F1);

            KeyConvert['`'          ]=KeyboardButton::Grave;
            for(i='0';i<='9';i++)KeyConvert[i]=KeyboardButton(int(KeyboardButton::_0)+i-'0');
            KeyConvert['-'          ]=KeyboardButton::Minus;
            KeyConvert['='          ]=KeyboardButton::Equals;
            KeyConvert['\\'         ]=KeyboardButton::BackSlash;
            KeyConvert[VK_BACK      ]=KeyboardButton::BackSpace;

            KeyConvert[VK_TAB       ]=KeyboardButton::Tab;
            KeyConvert['Q'          ]=KeyboardButton::Q;
            KeyConvert['W'          ]=KeyboardButton::W;
            KeyConvert['E'          ]=KeyboardButton::E;
            KeyConvert['R'          ]=KeyboardButton::R;
            KeyConvert['T'          ]=KeyboardButton::T;
            KeyConvert['Y'          ]=KeyboardButton::Y;
            KeyConvert['U'          ]=KeyboardButton::U;
            KeyConvert['I'          ]=KeyboardButton::I;
            KeyConvert['O'          ]=KeyboardButton::O;
            KeyConvert['P'          ]=KeyboardButton::P;
            KeyConvert['['          ]=KeyboardButton::LeftBracket;
            KeyConvert[']'          ]=KeyboardButton::RightBracket;

            KeyConvert[VK_CAPITAL   ]=KeyboardButton::CapsLock;
            KeyConvert['A'          ]=KeyboardButton::A;
            KeyConvert['S'          ]=KeyboardButton::S;
            KeyConvert['D'          ]=KeyboardButton::D;
            KeyConvert['F'          ]=KeyboardButton::F;
            KeyConvert['G'          ]=KeyboardButton::G;
            KeyConvert['H'          ]=KeyboardButton::H;
            KeyConvert['J'          ]=KeyboardButton::J;
            KeyConvert['K'          ]=KeyboardButton::K;
            KeyConvert['L'          ]=KeyboardButton::L;
            KeyConvert[';'          ]=KeyboardButton::Semicolon;
            KeyConvert['\''         ]=KeyboardButton::Apostrophe;
            KeyConvert[VK_RETURN    ]=KeyboardButton::Enter;

            KeyConvert[VK_LSHIFT    ]=KeyboardButton::LeftShift;
            KeyConvert['Z'          ]=KeyboardButton::Z;
            KeyConvert['X'          ]=KeyboardButton::X;
            KeyConvert['C'          ]=KeyboardButton::C;
            KeyConvert['V'          ]=KeyboardButton::V;
            KeyConvert['B'          ]=KeyboardButton::B;
            KeyConvert['N'          ]=KeyboardButton::N;
            KeyConvert['M'          ]=KeyboardButton::M;
            KeyConvert[','          ]=KeyboardButton::Comma;
            KeyConvert['.'          ]=KeyboardButton::Period;
            KeyConvert['/'          ]=KeyboardButton::Slash;
            KeyConvert[VK_RSHIFT    ]=KeyboardButton::RightShift;

            KeyConvert[VK_LCONTROL  ]=KeyboardButton::LeftCtrl;
            KeyConvert[VK_LWIN      ]=KeyboardButton::LeftOS;
            KeyConvert[VK_LMENU     ]=KeyboardButton::LeftAlt;
            KeyConvert[VK_SPACE     ]=KeyboardButton::Space;
            KeyConvert[VK_RMENU     ]=KeyboardButton::RightAlt;
            KeyConvert[VK_RWIN      ]=KeyboardButton::RightOS;
            KeyConvert[VK_RCONTROL  ]=KeyboardButton::RightCtrl;

            KeyConvert[VK_PAUSE     ]=KeyboardButton::Pause;
        //        KeyConvert[VK_CLEAR     ]=KeyboardButton::Clear;

            KeyConvert[VK_NUMPAD0   ]=KeyboardButton::Num0;
            KeyConvert[VK_NUMPAD1   ]=KeyboardButton::Num1;
            KeyConvert[VK_NUMPAD2   ]=KeyboardButton::Num2;
            KeyConvert[VK_NUMPAD3   ]=KeyboardButton::Num3;
            KeyConvert[VK_NUMPAD4   ]=KeyboardButton::Num4;
            KeyConvert[VK_NUMPAD5   ]=KeyboardButton::Num5;
            KeyConvert[VK_NUMPAD6   ]=KeyboardButton::Num6;
            KeyConvert[VK_NUMPAD7   ]=KeyboardButton::Num7;
            KeyConvert[VK_NUMPAD8   ]=KeyboardButton::Num8;
            KeyConvert[VK_NUMPAD9   ]=KeyboardButton::Num9;

            KeyConvert[VK_DECIMAL   ]=KeyboardButton::NumDecimal;
            KeyConvert[VK_DIVIDE    ]=KeyboardButton::NumDivide;
            KeyConvert[VK_MULTIPLY  ]=KeyboardButton::NumMultiply;
            KeyConvert[VK_SUBTRACT  ]=KeyboardButton::NumSubtract;
            KeyConvert[VK_ADD       ]=KeyboardButton::NumAdd;

            KeyConvert[VK_UP        ]=KeyboardButton::Up;
            KeyConvert[VK_DOWN      ]=KeyboardButton::Down;
            KeyConvert[VK_LEFT      ]=KeyboardButton::Left;
            KeyConvert[VK_RIGHT     ]=KeyboardButton::Right;

            KeyConvert[VK_INSERT    ]=KeyboardButton::Insert;
            KeyConvert[VK_DELETE    ]=KeyboardButton::Delete;
            KeyConvert[VK_HOME      ]=KeyboardButton::Home;
            KeyConvert[VK_END       ]=KeyboardButton::End;
            KeyConvert[VK_PRIOR     ]=KeyboardButton::PageUp;
            KeyConvert[VK_NEXT      ]=KeyboardButton::PageDown;

            KeyConvert[VK_NUMLOCK   ]=KeyboardButton::NumLock;
            KeyConvert[VK_SCROLL    ]=KeyboardButton::ScrollLock;

            //KeyConvert[VK_SHIFT       ]=kbLeftShift;
            //KeyConvert[VK_CONTROL ]=kbLeftCtrl;
            //KeyConvert[VK_MENU        ]=kbLeftAlt;

            KeyConvert[VK_OEM_1     ]=KeyboardButton::Semicolon;
            KeyConvert[VK_OEM_PLUS  ]=KeyboardButton::Equals;
            KeyConvert[VK_OEM_COMMA ]=KeyboardButton::Comma;
            KeyConvert[VK_OEM_MINUS ]=KeyboardButton::Minus;
            KeyConvert[VK_OEM_PERIOD]=KeyboardButton::Period;
            KeyConvert[VK_OEM_2     ]=KeyboardButton::Slash;
            KeyConvert[VK_OEM_3     ]=KeyboardButton::Grave;
            KeyConvert[VK_OEM_4     ]=KeyboardButton::LeftBracket;
            KeyConvert[VK_OEM_5     ]=KeyboardButton::BackSlash;
            KeyConvert[VK_OEM_6     ]=KeyboardButton::RightBracket;
            KeyConvert[VK_OEM_7     ]=KeyboardButton::Apostrophe;
        }

        KeyboardButton ConvertOSKey(uint key, uint32 lParam = 0)
        {
            if(key>=256)return(KeyboardButton::NONE);

            if(key==VK_SHIFT)
            {
                UINT scancode = (lParam & 0x00FF0000) >> 16;
                UINT vk = MapVirtualKeyW(scancode, MAPVK_VSC_TO_VK_EX);
                if(vk == VK_RSHIFT)
                    return KeyboardButton::RightShift;
                if(vk == VK_LSHIFT)
                    return KeyboardButton::LeftShift;
                if((GetAsyncKeyState(VK_RSHIFT)>>15)&1)
                    return KeyboardButton::RightShift;
                return KeyboardButton::LeftShift;
            }
            else
            if(key==VK_CONTROL)
            {
                if(lParam & (1 << 24))
                    return KeyboardButton::RightCtrl;
                else
                    return KeyboardButton::LeftCtrl;
            }
            else
            if(key==VK_MENU)
            {
                if(lParam & (1 << 24))
                    return KeyboardButton::RightAlt;
                else
                    return KeyboardButton::LeftAlt;
            }

    #ifdef _DEBUG
            if(KeyConvert[key]==KeyboardButton::NONE)
            {
                wchar_t name[64];

                ::GetKeyNameTextW(lParam ? lParam : (key << 16),name,64);

                PlatformLogVerbose( WideString(L"Unknow Key: " )+WideString::numberOf(key)
                            +WideString(L" ,name: "     )+WideString(name));
            }
    #endif // _DEBUG

            return KeyConvert[key];
        }

        static EventHeader event_header;
        static WindowEventData window_event_data;

        static bool IsWindowSystemMessage(uint32 msg)
        {
            switch(msg)
            {
                case WM_CLOSE:
                case WM_SIZE:
                case WM_ACTIVATE:
                case WM_DPICHANGED:
                case WM_DISPLAYCHANGE:
                case WM_SETCURSOR:
                case WM_MOUSEACTIVATE:
                case WM_INPUTLANGCHANGE:
                case WM_IME_STARTCOMPOSITION:
                case WM_IME_COMPOSITION:
                case WM_IME_ENDCOMPOSITION:
                    return true;
            }

            return false;
        }

        void WMProcDestroy(EventDispatcher *ie,uint32,uint32)
        {
            event_header.type   =InputEventSource::Window;
            event_header.index  =0;
            event_header.id     =(uint16)WindowEventID::Close;

            ie->OnEvent(event_header,window_event_data.data);
            PostQuitMessage(0);
        }

        #define WMEF_WINDOW_SYS(name,win_id) void name(EventDispatcher *ie,uint32 wParam,uint32 lParam) \
            { \
                event_header.type   =InputEventSource::Window; \
                event_header.index  =0; \
                event_header.id     =(uint16)WindowEventID::win_id; \
                window_event_data.wparam = wParam; \
                window_event_data.lparam = lParam; \
                ie->OnEvent(event_header,window_event_data.data); \
            }

        WMEF_WINDOW_SYS(WMProcDpiChanged,      DpiChanged);
        WMEF_WINDOW_SYS(WMProcDisplayChange,  DisplayChange);
        WMEF_WINDOW_SYS(WMProcSetCursor,      SetCursor);
        WMEF_WINDOW_SYS(WMProcMouseActivate,  MouseActivate);
        WMEF_WINDOW_SYS(WMProcInputLangChange,InputLangChange);
        WMEF_WINDOW_SYS(WMProcImeStart,       ImeStartComposition);
        WMEF_WINDOW_SYS(WMProcImeComposition, ImeComposition);
        WMEF_WINDOW_SYS(WMProcImeEnd,         ImeEndComposition);

        #undef WMEF_WINDOW_SYS

        static MouseEventData mouse_event_data;

        #define WMEF_MOUSE(mouse_button,mouse_action)   void WMProcMouse##mouse_button##mouse_action(EventDispatcher *ie,uint32 wParam,uint32 lParam)    \
            {   \
                mouse_event_data.x=GET_X_LPARAM(lParam); \
                mouse_event_data.y=GET_Y_LPARAM(lParam); \
                mouse_event_data.button=(uint8)MouseButton::mouse_button;    \
                mouse_event_data.action=(uint8)MouseAction::mouse_action;    \
                \
                event_header.type   =InputEventSource::Mouse;  \
                event_header.index  =0;   \
                event_header.id     =(uint16)MouseAction::mouse_action; \
                \
                ie->OnEvent(event_header,mouse_event_data.data);    \
            }

            WMEF_MOUSE(Left,Pressed);
            WMEF_MOUSE(Left,Released);
            WMEF_MOUSE(Left,DblClicked);

            WMEF_MOUSE(Mid,Pressed);
            WMEF_MOUSE(Mid,Released);
            WMEF_MOUSE(Mid,DblClicked);

            WMEF_MOUSE(Right,Pressed);
            WMEF_MOUSE(Right,Released);
            WMEF_MOUSE(Right,DblClicked);

            void WMProcMouseMove(EventDispatcher *ie,uint32 wParam,uint32 lParam)
            {
                mouse_event_data.x=GET_X_LPARAM(lParam);
                mouse_event_data.y=GET_Y_LPARAM(lParam);
                mouse_event_data.button=0;
                mouse_event_data.action=(uint8)MouseAction::Move;

                event_header.type   =InputEventSource::Mouse;
                event_header.index  =0;
                event_header.id     =(uint16)MouseAction::Move;

                ie->OnEvent(event_header,mouse_event_data.data);
            }
        #undef WMEF_MOUSE

        #define WMEF_MOUSE_X(mouse_action)   void WMProcMouseX##mouse_action(EventDispatcher *ie,uint32 wParam,uint32 lParam)    \
            {   \
                mouse_event_data.x=GET_X_LPARAM(lParam); \
                mouse_event_data.y=GET_Y_LPARAM(lParam); \
                const WORD xbtn=GET_XBUTTON_WPARAM(wParam); \
                mouse_event_data.button=(uint8)((xbtn==XBUTTON1)?MouseButton::X1:MouseButton::X2); \
                mouse_event_data.action=(uint8)MouseAction::mouse_action;  \
                \
                event_header.type   =InputEventSource::Mouse;  \
                event_header.index  =0;   \
                event_header.id     =(uint16)MouseAction::mouse_action; \
                \
                ie->OnEvent(event_header,mouse_event_data.data);    \
            }

            WMEF_MOUSE_X(Pressed);
            WMEF_MOUSE_X(Released);
            WMEF_MOUSE_X(DblClicked);
        #undef WMEF_MOUSE_X

        #define WMEF2(name) void name(EventDispatcher *ie,uint32 wParam,uint32 lParam)
            WMEF2(WMProcMouseWheel)
            {
                const int zDelta=GET_WHEEL_DELTA_WPARAM(wParam);

                mouse_event_data.x=0;
                mouse_event_data.y=(int16)(zDelta / WHEEL_DELTA);
                mouse_event_data.button=0;
                mouse_event_data.action=(uint8)MouseAction::Wheel;

                event_header.type   =InputEventSource::Mouse;
                event_header.index  =0;
                event_header.id     =(uint16)MouseAction::Wheel;

                ie->OnEvent(event_header,mouse_event_data.data);
            }

            WMEF2(WMProcMouseHWheel)
            {
                const int zDelta=GET_WHEEL_DELTA_WPARAM(wParam);

                mouse_event_data.x=(int16)(zDelta / WHEEL_DELTA);
                mouse_event_data.y=0;
                mouse_event_data.button=0;
                mouse_event_data.action=(uint8)MouseAction::Wheel;

                event_header.type   =InputEventSource::Mouse;
                event_header.index  =0;
                event_header.id     =(uint16)MouseAction::Wheel;

                ie->OnEvent(event_header,mouse_event_data.data);
            }

            WMEF2(WMProcSize)
            {
                event_header.type   =InputEventSource::Window;
                event_header.index  =0;
                event_header.id     =(uint16)WindowEventID::Resize;

                window_event_data.data = 0;
                window_event_data.width =LOWORD(lParam);
                window_event_data.height=HIWORD(lParam);

                ie->OnEvent(event_header,window_event_data.data);
            }
        #undef WMEF2

#if HGL_HAS_WIN_POINTER_API
            static PointerEventData pointer_event_data;
            static PointerExtendedInfo pointer_extended_info;

        #define WMEF_POINTER(name) void name(EventDispatcher *ie,uint32 wParam,uint32 lParam)
            WMEF_POINTER(WMProcPointerDown)
            {
                UINT32 pointerId = GET_POINTERID_WPARAM(wParam);
                POINTER_INFO pointerInfo;

                if(GetPointerInfo(pointerId, &pointerInfo))
                {
                    pointer_event_data.x = pointerInfo.ptPixelLocation.x;
                    pointer_event_data.y = pointerInfo.ptPixelLocation.y;

                    // 设置基本信息
                    pointer_extended_info.pointer_id = pointerId;
                    pointer_extended_info.timestamp = pointerInfo.dwTime;

                    // 设置设备类型
                    switch(pointerInfo.pointerType)
                    {
                        case PT_POINTER:    pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                        case PT_TOUCH:      pointer_event_data.device_type = (uint8)PointerDeviceType::Touch; break;
                        case PT_PEN:        pointer_event_data.device_type = (uint8)PointerDeviceType::Pen; break;
                        case PT_MOUSE:      pointer_event_data.device_type = (uint8)PointerDeviceType::Mouse; break;
                        default:            pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                    }

                    // 设置按钮状态
                    if(pointerInfo.pointerFlags & POINTER_FLAG_FIRSTBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Primary;
                    else if(pointerInfo.pointerFlags & POINTER_FLAG_SECONDBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Secondary;
                    else if(pointerInfo.pointerFlags & POINTER_FLAG_THIRDBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Tertiary;
                    else
                        pointer_event_data.button = (uint8)PointerButton::None;

                    // 如果是触控笔，获取详细信息
                    pointer_event_data.pressure = 0;
                    pointer_extended_info.tilt_x = 0;
                    pointer_extended_info.tilt_y = 0;
                    pointer_extended_info.rotation = 0;
                    pointer_extended_info.is_eraser = false;
                    pointer_extended_info.is_inverted = false;
                    pointer_extended_info.is_barrel_pressed = false;

                    if(pointerInfo.pointerType == PT_PEN)
                    {
                        POINTER_PEN_INFO penInfo;
                        if(GetPointerPenInfo(pointerId, &penInfo))
                        {
                            pointer_event_data.pressure = penInfo.pressure;
                            pointer_extended_info.tilt_x = penInfo.tiltX;
                            pointer_extended_info.tilt_y = penInfo.tiltY;
                            pointer_extended_info.rotation = penInfo.rotation;
                            pointer_extended_info.is_eraser = (penInfo.penFlags & PEN_FLAG_ERASER) != 0;
                            pointer_extended_info.is_inverted = (penInfo.penFlags & PEN_FLAG_INVERTED) != 0;
                            pointer_extended_info.is_barrel_pressed = (penInfo.penFlags & PEN_FLAG_BARREL) != 0;
                        }
                    }

                    event_header.type   = InputEventSource::Pointer;
                    event_header.index  = 0;
                    event_header.id     = (uint16)PointerEventID::Down;

                    // 将扩展信息设置到事件分发器
                    PointerEvent* pointer_event = dynamic_cast<PointerEvent*>(ie);
                    if(pointer_event)
                        pointer_event->extended_info = pointer_extended_info;

                    ie->OnEvent(event_header, pointer_event_data.data);
                }
            }

            WMEF_POINTER(WMProcPointerUp)
            {
                UINT32 pointerId = GET_POINTERID_WPARAM(wParam);
                POINTER_INFO pointerInfo;

                if(GetPointerInfo(pointerId, &pointerInfo))
                {
                    pointer_event_data.x = pointerInfo.ptPixelLocation.x;
                    pointer_event_data.y = pointerInfo.ptPixelLocation.y;

                    pointer_extended_info.pointer_id = pointerId;
                    pointer_extended_info.timestamp = pointerInfo.dwTime;

                    switch(pointerInfo.pointerType)
                    {
                        case PT_POINTER:    pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                        case PT_TOUCH:      pointer_event_data.device_type = (uint8)PointerDeviceType::Touch; break;
                        case PT_PEN:        pointer_event_data.device_type = (uint8)PointerDeviceType::Pen; break;
                        case PT_MOUSE:      pointer_event_data.device_type = (uint8)PointerDeviceType::Mouse; break;
                        default:            pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                    }

                    if(pointerInfo.pointerFlags & POINTER_FLAG_FIRSTBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Primary;
                    else if(pointerInfo.pointerFlags & POINTER_FLAG_SECONDBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Secondary;
                    else if(pointerInfo.pointerFlags & POINTER_FLAG_THIRDBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Tertiary;
                    else
                        pointer_event_data.button = (uint8)PointerButton::None;

                    pointer_event_data.pressure = 0;
                    pointer_extended_info.tilt_x = 0;
                    pointer_extended_info.tilt_y = 0;
                    pointer_extended_info.rotation = 0;
                    pointer_extended_info.is_eraser = false;
                    pointer_extended_info.is_inverted = false;
                    pointer_extended_info.is_barrel_pressed = false;

                    if(pointerInfo.pointerType == PT_PEN)
                    {
                        POINTER_PEN_INFO penInfo;
                        if(GetPointerPenInfo(pointerId, &penInfo))
                        {
                            pointer_event_data.pressure = penInfo.pressure;
                            pointer_extended_info.tilt_x = penInfo.tiltX;
                            pointer_extended_info.tilt_y = penInfo.tiltY;
                            pointer_extended_info.rotation = penInfo.rotation;
                            pointer_extended_info.is_eraser = (penInfo.penFlags & PEN_FLAG_ERASER) != 0;
                            pointer_extended_info.is_inverted = (penInfo.penFlags & PEN_FLAG_INVERTED) != 0;
                            pointer_extended_info.is_barrel_pressed = (penInfo.penFlags & PEN_FLAG_BARREL) != 0;
                        }
                    }

                    event_header.type   = InputEventSource::Pointer;
                    event_header.index  = 0;
                    event_header.id     = (uint16)PointerEventID::Up;

                    PointerEvent* pointer_event = dynamic_cast<PointerEvent*>(ie);
                    if(pointer_event)
                        pointer_event->extended_info = pointer_extended_info;

                    ie->OnEvent(event_header, pointer_event_data.data);
                }
            }

            WMEF_POINTER(WMProcPointerUpdate)
            {
                UINT32 pointerId = GET_POINTERID_WPARAM(wParam);
                POINTER_INFO pointerInfo;

                if(GetPointerInfo(pointerId, &pointerInfo))
                {
                    pointer_event_data.x = pointerInfo.ptPixelLocation.x;
                    pointer_event_data.y = pointerInfo.ptPixelLocation.y;

                    pointer_extended_info.pointer_id = pointerId;
                    pointer_extended_info.timestamp = pointerInfo.dwTime;

                    switch(pointerInfo.pointerType)
                    {
                        case PT_POINTER:    pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                        case PT_TOUCH:      pointer_event_data.device_type = (uint8)PointerDeviceType::Touch; break;
                        case PT_PEN:        pointer_event_data.device_type = (uint8)PointerDeviceType::Pen; break;
                        case PT_MOUSE:      pointer_event_data.device_type = (uint8)PointerDeviceType::Mouse; break;
                        default:            pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                    }

                    if(pointerInfo.pointerFlags & POINTER_FLAG_FIRSTBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Primary;
                    else if(pointerInfo.pointerFlags & POINTER_FLAG_SECONDBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Secondary;
                    else if(pointerInfo.pointerFlags & POINTER_FLAG_THIRDBUTTON)
                        pointer_event_data.button = (uint8)PointerButton::Tertiary;
                    else
                        pointer_event_data.button = (uint8)PointerButton::None;

                    pointer_event_data.pressure = 0;
                    pointer_extended_info.tilt_x = 0;
                    pointer_extended_info.tilt_y = 0;
                    pointer_extended_info.rotation = 0;
                    pointer_extended_info.is_eraser = false;
                    pointer_extended_info.is_inverted = false;
                    pointer_extended_info.is_barrel_pressed = false;

                    if(pointerInfo.pointerType == PT_PEN)
                    {
                        POINTER_PEN_INFO penInfo;
                        if(GetPointerPenInfo(pointerId, &penInfo))
                        {
                            pointer_event_data.pressure = penInfo.pressure;
                            pointer_extended_info.tilt_x = penInfo.tiltX;
                            pointer_extended_info.tilt_y = penInfo.tiltY;
                            pointer_extended_info.rotation = penInfo.rotation;
                            pointer_extended_info.is_eraser = (penInfo.penFlags & PEN_FLAG_ERASER) != 0;
                            pointer_extended_info.is_inverted = (penInfo.penFlags & PEN_FLAG_INVERTED) != 0;
                            pointer_extended_info.is_barrel_pressed = (penInfo.penFlags & PEN_FLAG_BARREL) != 0;
                        }
                    }

                    event_header.type   = InputEventSource::Pointer;
                    event_header.index  = 0;
                    event_header.id     = (uint16)PointerEventID::Update;

                    PointerEvent* pointer_event = dynamic_cast<PointerEvent*>(ie);
                    if(pointer_event)
                        pointer_event->extended_info = pointer_extended_info;

                    ie->OnEvent(event_header, pointer_event_data.data);
                }
            }

            WMEF_POINTER(WMProcPointerEnter)
            {
                UINT32 pointerId = GET_POINTERID_WPARAM(wParam);
                POINTER_INFO pointerInfo;

                if(GetPointerInfo(pointerId, &pointerInfo))
                {
                    pointer_event_data.x = pointerInfo.ptPixelLocation.x;
                    pointer_event_data.y = pointerInfo.ptPixelLocation.y;

                    pointer_extended_info.pointer_id = pointerId;
                    pointer_extended_info.timestamp = pointerInfo.dwTime;

                    switch(pointerInfo.pointerType)
                    {
                        case PT_POINTER:    pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                        case PT_TOUCH:      pointer_event_data.device_type = (uint8)PointerDeviceType::Touch; break;
                        case PT_PEN:        pointer_event_data.device_type = (uint8)PointerDeviceType::Pen; break;
                        case PT_MOUSE:      pointer_event_data.device_type = (uint8)PointerDeviceType::Mouse; break;
                        default:            pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                    }

                    pointer_event_data.button = (uint8)PointerButton::None;
                    pointer_event_data.pressure = 0;
                    pointer_extended_info.tilt_x = 0;
                    pointer_extended_info.tilt_y = 0;
                    pointer_extended_info.rotation = 0;
                    pointer_extended_info.is_eraser = false;
                    pointer_extended_info.is_inverted = false;
                    pointer_extended_info.is_barrel_pressed = false;

                    event_header.type   = InputEventSource::Pointer;
                    event_header.index  = 0;
                    event_header.id     = (uint16)PointerEventID::Enter;

                    PointerEvent* pointer_event = dynamic_cast<PointerEvent*>(ie);
                    if(pointer_event)
                        pointer_event->extended_info = pointer_extended_info;

                    ie->OnEvent(event_header, pointer_event_data.data);
                }
            }

            WMEF_POINTER(WMProcPointerLeave)
            {
                UINT32 pointerId = GET_POINTERID_WPARAM(wParam);
                POINTER_INFO pointerInfo;

                if(GetPointerInfo(pointerId, &pointerInfo))
                {
                    pointer_event_data.x = pointerInfo.ptPixelLocation.x;
                    pointer_event_data.y = pointerInfo.ptPixelLocation.y;

                    pointer_extended_info.pointer_id = pointerId;
                    pointer_extended_info.timestamp = pointerInfo.dwTime;

                    switch(pointerInfo.pointerType)
                    {
                        case PT_POINTER:    pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                        case PT_TOUCH:      pointer_event_data.device_type = (uint8)PointerDeviceType::Touch; break;
                        case PT_PEN:        pointer_event_data.device_type = (uint8)PointerDeviceType::Pen; break;
                        case PT_MOUSE:      pointer_event_data.device_type = (uint8)PointerDeviceType::Mouse; break;
                        default:            pointer_event_data.device_type = (uint8)PointerDeviceType::None; break;
                    }

                    pointer_event_data.button = (uint8)PointerButton::None;
                    pointer_event_data.pressure = 0;
                    pointer_extended_info.tilt_x = 0;
                    pointer_extended_info.tilt_y = 0;
                    pointer_extended_info.rotation = 0;
                    pointer_extended_info.is_eraser = false;
                    pointer_extended_info.is_inverted = false;
                    pointer_extended_info.is_barrel_pressed = false;

                    event_header.type   = InputEventSource::Pointer;
                    event_header.index  = 0;
                    event_header.id     = (uint16)PointerEventID::Leave;

                    PointerEvent* pointer_event = dynamic_cast<PointerEvent*>(ie);
                    if(pointer_event)
                        pointer_event->extended_info = pointer_extended_info;

                    ie->OnEvent(event_header, pointer_event_data.data);
                }
            }
        #undef WMEF_POINTER
#endif // HGL_HAS_WIN_POINTER_API

            static TouchEventData touch_event_data;

        #define WMEF_TOUCH(name) void name(EventDispatcher *ie,uint32 wParam,uint32 lParam)
            WMEF_TOUCH(WMProcTouch)
            {
                UINT cInputs = LOWORD(wParam);
                HTOUCHINPUT hTouchInput = reinterpret_cast<HTOUCHINPUT>(static_cast<UINT_PTR>(lParam));

                if(cInputs > 0)
                {
                    if(GetTouchInputInfo(hTouchInput, cInputs, WinTouchInputBuffer, sizeof(TOUCHINPUT)))
                    {
                        TouchEvent* touch_event = dynamic_cast<TouchEvent*>(ie);

                        if(touch_event && cInputs <= MAX_TOUCH_POINTS)
                        {
                            // Use the Windows-specific function to update touch event
                            UpdateTouchEventFromWindowsTouch_Windows(touch_event, cInputs, WinTouchInputBuffer);

                            // Use the first touch point for event data
                            touch_event_data.x = WinTouchInputBuffer[0].x / 100;
                            touch_event_data.y = WinTouchInputBuffer[0].y / 100;
                            touch_event_data.touch_count = cInputs;

                            event_header.type = InputEventSource::Touch;
                            event_header.index = 0;

                            // Determine event type based on flags
                            if(WinTouchInputBuffer[0].dwFlags & TOUCHEVENTF_DOWN)
                                event_header.id = (uint16)TouchEventID::Down;
                            else if(WinTouchInputBuffer[0].dwFlags & TOUCHEVENTF_UP)
                                event_header.id = (uint16)TouchEventID::Up;
                            else if(WinTouchInputBuffer[0].dwFlags & TOUCHEVENTF_MOVE)
                                event_header.id = (uint16)TouchEventID::Move;

                            ie->OnEvent(event_header, touch_event_data.data);
                        }

                        CloseTouchInputHandle(hTouchInput);
                    }
                }
            }
        #undef WMEF_TOUCH

            static GestureEventData gesture_event_data;
            static GestureExtendedInfo gesture_extended_info;

        #define WMEF_GESTURE(name) void name(EventDispatcher *ie,uint32 wParam,uint32 lParam)
            WMEF_GESTURE(WMProcGesture)
            {
                GESTUREINFO gi;
                ZeroMemory(&gi, sizeof(GESTUREINFO));
                gi.cbSize = sizeof(GESTUREINFO);

                HGESTUREINFO hGestureInfo = reinterpret_cast<HGESTUREINFO>(static_cast<UINT_PTR>(lParam));

                if(GetGestureInfo(hGestureInfo, &gi))
                {
                    gesture_event_data.x = gi.ptsLocation.x;
                    gesture_event_data.y = gi.ptsLocation.y;
                    gesture_event_data.flags = gi.dwFlags;

                    gesture_extended_info.gesture_id = gi.ullArguments;
                    gesture_extended_info.timestamp = gi.dwID;
                    gesture_extended_info.sequence_id = gi.dwSequenceID;

                    // 判断手势类型
                    switch(gi.dwID)
                    {
                        case GID_BEGIN:
                            gesture_event_data.gesture_type = (uint8)GestureType::Begin;
                            event_header.id = (uint16)GestureEventID::Begin;
                            break;
                        case GID_END:
                            gesture_event_data.gesture_type = (uint8)GestureType::End;
                            event_header.id = (uint16)GestureEventID::End;
                            break;
                        case GID_ZOOM:
                            gesture_event_data.gesture_type = (uint8)GestureType::Zoom;
                            gesture_extended_info.distance = (int32)gi.ullArguments;
                            event_header.id = (uint16)GestureEventID::Update;
                            break;
                        case GID_PAN:
                            gesture_event_data.gesture_type = (uint8)GestureType::Pan;
                            event_header.id = (uint16)GestureEventID::Update;
                            break;
                        case GID_ROTATE:
                            gesture_event_data.gesture_type = (uint8)GestureType::Rotate;
                            gesture_extended_info.argument = (int32)gi.ullArguments;
                            event_header.id = (uint16)GestureEventID::Update;
                            break;
                        case GID_TWOFINGERTAP:
                            gesture_event_data.gesture_type = (uint8)GestureType::TwoFingerTap;
                            event_header.id = (uint16)GestureEventID::Update;
                            break;
                        case GID_PRESSANDTAP:
                            gesture_event_data.gesture_type = (uint8)GestureType::PressAndTap;
                            event_header.id = (uint16)GestureEventID::Update;
                            break;
                        default:
                            gesture_event_data.gesture_type = (uint8)GestureType::None;
                            event_header.id = (uint16)GestureEventID::Update;
                            break;
                    }

                    event_header.type = InputEventSource::Gesture;
                    event_header.index = 0;

                    GestureEvent* gesture_event = dynamic_cast<GestureEvent*>(ie);
                    if(gesture_event)
                        gesture_event->extended_info = gesture_extended_info;

                    ie->OnEvent(event_header, gesture_event_data.data);

                    CloseGestureInfoHandle(hGestureInfo);
                }
            }
        #undef WMEF_GESTURE

            static KeyboardEventData keyboard_event_data;

        #define WMEF1(name) void name(EventDispatcher *ie,uint32 wParam,uint32 lParam)
            WMEF1(WMProcKeyDown)
            {
                event_header.type   =InputEventSource::Keyboard;
                event_header.index  =0;
                event_header.id     =(uint16)KeyboardEventID::Pressed;

                keyboard_event_data.key=(uint32)ConvertOSKey(wParam,lParam);

                ie->OnEvent(event_header,keyboard_event_data.data);
            }

            WMEF1(WMProcKeyUp)
            {
                event_header.type   =InputEventSource::Keyboard;
                event_header.index  =0;
                event_header.id     =(uint16)KeyboardEventID::Released;

                keyboard_event_data.key=(uint32)ConvertOSKey(wParam,lParam);

                ie->OnEvent(event_header,keyboard_event_data.data);
            }

            WMEF1(WMProcChar)
            {
                event_header.type   =InputEventSource::Keyboard;
                event_header.index  =0;
                event_header.id     =(uint16)KeyboardEventID::Char;

                keyboard_event_data.ch=(wchar_t)wParam;

                ie->OnEvent(event_header,keyboard_event_data.data);
            }

            WMEF1(WMProcActive)
            {
                //if(JoyPlugIn)
                //    JoyInterface.SetInputActive(wParam);

                event_header.type   =InputEventSource::Window;
                event_header.index  =0;
                event_header.id     =(uint16)WindowEventID::Active;

                window_event_data.active=wParam;

                ie->OnEvent(event_header,window_event_data.data);
            }
        #undef WMEF1
    }//namespace

    void InitMessageProc()
    {
        InitKeyConvert();

        //if(joy)
        //    LoadJoystick(win->hInstance,win->hWnd);

    #define WM_MAP(wm,func) WMProc[wm]=func;

        WM_MAP(WM_CLOSE             ,WMProcDestroy);
        WM_MAP(WM_LBUTTONDOWN       ,WMProcMouseLeftPressed);
        WM_MAP(WM_LBUTTONUP         ,WMProcMouseLeftReleased);
        WM_MAP(WM_LBUTTONDBLCLK     ,WMProcMouseLeftDblClicked);
        WM_MAP(WM_MBUTTONDOWN       ,WMProcMouseMidPressed);
        WM_MAP(WM_MBUTTONUP         ,WMProcMouseMidReleased);
        WM_MAP(WM_MBUTTONDBLCLK     ,WMProcMouseMidDblClicked);
        WM_MAP(WM_RBUTTONDOWN       ,WMProcMouseRightPressed);
        WM_MAP(WM_RBUTTONUP         ,WMProcMouseRightReleased);
        WM_MAP(WM_RBUTTONDBLCLK     ,WMProcMouseRightDblClicked);
        WM_MAP(WM_MOUSEWHEEL        ,WMProcMouseWheel);
        WM_MAP(WM_MOUSEHWHEEL       ,WMProcMouseHWheel);
        WM_MAP(WM_MOUSEMOVE         ,WMProcMouseMove);
        WM_MAP(WM_KEYDOWN           ,WMProcKeyDown);
        WM_MAP(WM_KEYUP             ,WMProcKeyUp);
        WM_MAP(WM_SYSKEYDOWN        ,WMProcKeyDown);
        WM_MAP(WM_SYSKEYUP          ,WMProcKeyUp);
        WM_MAP(WM_CHAR              ,WMProcChar);
        WM_MAP(WM_SYSCHAR           ,WMProcChar);
        WM_MAP(WM_ACTIVATE          ,WMProcActive);
        WM_MAP(WM_SIZE              ,WMProcSize);
        WM_MAP(WM_DPICHANGED        ,WMProcDpiChanged);
        WM_MAP(WM_DISPLAYCHANGE     ,WMProcDisplayChange);
        WM_MAP(WM_SETCURSOR         ,WMProcSetCursor);
        WM_MAP(WM_MOUSEACTIVATE     ,WMProcMouseActivate);
        WM_MAP(WM_INPUTLANGCHANGE   ,WMProcInputLangChange);
        WM_MAP(WM_IME_STARTCOMPOSITION,WMProcImeStart);
        WM_MAP(WM_IME_COMPOSITION   ,WMProcImeComposition);
        WM_MAP(WM_IME_ENDCOMPOSITION,WMProcImeEnd);
    #if HGL_HAS_WIN_POINTER_API
        WM_MAP(WM_POINTERDOWN       ,WMProcPointerDown);
        WM_MAP(WM_POINTERUP         ,WMProcPointerUp);
        WM_MAP(WM_POINTERUPDATE     ,WMProcPointerUpdate);
        WM_MAP(WM_POINTERENTER      ,WMProcPointerEnter);
        WM_MAP(WM_POINTERLEAVE      ,WMProcPointerLeave);
    #endif // HGL_HAS_WIN_POINTER_API
        WM_MAP(WM_TOUCH             ,WMProcTouch);
        WM_MAP(WM_GESTURE           ,WMProcGesture);

        WM_MAP(WM_XBUTTONDOWN       ,WMProcMouseXPressed);
        WM_MAP(WM_XBUTTONUP         ,WMProcMouseXReleased);
        WM_MAP(WM_XBUTTONDBLCLK     ,WMProcMouseXDblClicked);

    #undef WM_MAP
    }

    LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if(uMsg<2048)
            if(WMProc[uMsg])
            {
                Window *win=(Window *)GetWindowLongPtrW(hWnd,GWLP_USERDATA);

                if(win)
                {
                    EventDispatcher *ie = IsWindowSystemMessage(uMsg) ? static_cast<EventDispatcher *>(win) : win->GetEventDispatcher();
                    WMProc[uMsg](ie,wParam,lParam);
                }

                // 避免 Alt 快捷键触发 DefWindowProc 导致系统蜂鸣并进入 SC_KEYMENU 模态循环（保留 Alt+F4 退出程序）
                if(uMsg==WM_SYSKEYDOWN || uMsg==WM_SYSKEYUP || uMsg==WM_SYSCHAR)
                {
                    if(wParam!=VK_F4)
                        return 0;
                }
            }

        return (DefWindowProcW(hWnd, uMsg, wParam, lParam));
    }

    void InitNativeWindowSystem()
    {
        InitMessageProc();
    }
}//namespace hgl
