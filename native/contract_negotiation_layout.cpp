#include "form_layout.hpp"
#include "ui_kit_screen.hpp"
#include <algorithm>
#include <array>

namespace cm::aot {
void layout_contract_negotiation(State& s, std::uint32_t display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const GuestScreen screen{c, display};
    ui::Stopwatch stopwatch;
    const auto decline=[](std::string_view reason,std::string_view slot){ui::note_decline("contract negotiation",{reason,slot});};
    // Binding: the title bar, the tab bar (its backing and its three tabs), the fields and, on the clauses tab, the amounts
    // grid on the same rectangle, and the footer. A slot found twice (a third grid on the fields' rectangle) declines.
    int title=-1,tab_background=-1,tabs=-1,fields=-1,amounts=-1,footer=-1;
    const unsigned grid_count=ui::grid_count(screen);
    const unsigned control_count=ui::control_count(screen);
    const auto claim=[](int& slot,unsigned i){ if(slot>=0)return false; slot=int(i); return true; };
    for(unsigned i=0;i<grid_count;++i) {
        const auto box=screen.rect(screen.grid(i)); const unsigned columns=screen.columns(screen.grid(i));
        bool ok=true;
        if(box==ScreenRect{100,10,790,70})ok=claim(title,i);
        else if(box==ScreenRect{100,140,790,175} && columns==1)ok=claim(tab_background,i);
        else if(box==ScreenRect{100,140,790,175} && columns==3)ok=claim(tabs,i);
        else if(box==ScreenRect{110,185,780,545})ok=claim(fields,i) || claim(amounts,i);
        else if(box==ScreenRect{100,555,790,590} && screen.rows(screen.grid(i))==1)ok=claim(footer,i);
        if(!ok)return decline("ambiguous","grid");
    }
    if(title<0)return decline("missing","title");
    if(tabs<0 || tab_background<0)return decline("missing","tabs");
    if(fields<0)return decline("missing","fields");
    if(footer<0)return decline("missing","footer");
    const auto history=c.u32(c.toc(-0x7bb0)+0x10);
    const unsigned tab=c.u32(history+0x1c),columns=screen.columns(screen.grid(fields)),rows=screen.rows(screen.grid(fields));
    if(!rows || rows>30 || (tab==1 && columns!=7) || (tab==2 && columns!=9) ||
       (tab==3 && (columns!=3 || amounts<0 || screen.columns(screen.grid(amounts))!=9 || screen.rows(screen.grid(amounts))!=rows)))
        return decline("unknown tab","fields");
    const unsigned button_count=screen.columns(screen.grid(footer));
    if(button_count<2 || button_count>3)return decline("button count","footer");
    const ScreenLayout shell{canvas};
    auto available=shell.content(185);
    const int width=std::min(960,available.width());
    available.left+=(available.width()-width)/2; available.right=available.left+width;
    // Preserve visible rows and scroll state. Sparse tabs keep their legend
    // at the original last row, while row spacing has a finite upper bound.
    const std::array<FormTrack,1> sections{{{360,1,int(rows)*30+16}}};
    const auto body=form_tracks(available,sections,false).front();
    const ScreenRect tab_bar{body.left-10,140,body.right+10,175};
    // AutoGrid reserves 22px when its last populated row exceeds capacity.
    // Explicit X overrides must reserve it too, including before the first
    // AutoGrid refresh has created the scrollbar.
    const int gutter=(c.i32(screen.grid(fields)+0x14)+1>int(rows) ||
                     (amounts>=0 && c.i32(screen.grid(amounts)+0x14)+1>int(rows)))?22:0;
    auto field_space=body; field_space.right-=gutter;
    const std::array<FormTrack,7> basic{{{32},{335-gutter,1},{32},{168},{32},{32},{32}}};
    // The detailed tab's gutter comes out of the last column (128 holds the original's 102 with room to spare), not out of
    // the clause labels: their column stays 236, which the original's longest label (222 px) needs.
    const std::array<FormTrack,9> detailed{{{32},{18},{236,1},{32},{144},{32},{32},{16},{128-gutter}}};
    const auto tracks=tab==1?form_tracks(field_space,basic,true):form_tracks(field_space,detailed,true);
    // The kit's row in the canvas's bottom band, right-aligned to the fields.
    const auto row=ui::buttons({body.left,canvas.height-ui::token::inset-ui::token::button_height,body.right,canvas.height-ui::token::inset},
                               {button_count,0,0});
    if(const auto reason=ui::problem(row);!reason.empty())return decline(reason,"footer");
    stopwatch.commit_starts();
    const ui::Commit commit(s,c,screen);
    for(unsigned i=0;i<control_count;++i) {
        const auto at=screen.control(i); const int owner=c.i16(at+0x72);
        const int left=c.i32(at+0x28),right=c.i32(at+0x2c);
        if(owner==title && left && right) {
            const auto box=DetailsLayout::centered_text({left,0,right,0},screen.rect(screen.grid(title)),shell.title());
            c.put32(at+0x28,box.left); c.put32(at+0x2c,box.right);
        } else if(owner==fields || (amounts>=0 && owner==amounts)) {
            if(left && right) {
                // Paragraphs and their separately measured links move by the
                // same amount. Expanding available width never scales glyphs.
                c.put32(at+0x28,left+body.left-110);
                c.put32(at+0x2c,!c.u32(at+8) && right==770?field_space.right-10:right+body.left-110);
            } else {
                const unsigned col=c.u32(at+0x20);
                if(tab==3 && owner==fields && col==2) {
                    // Clause labels span the remaining row except on the
                    // amount row, which shares its space with another grid.
                    bool amount_row=false;
                    for(unsigned j=0;j<control_count && !amount_row;++j)
                        amount_row=c.i16(screen.control(j)+0x72)==amounts && c.u32(screen.control(j)+0x24)==c.u32(at+0x24);
                    c.put32(at+0x28,tracks[2].left+2);
                    c.put32(at+0x2c,amount_row?tracks[2].right-2:field_space.right-2);
                } else if(col<tracks.size()) {
                    c.put32(at+0x28,tracks[col].left+2); c.put32(at+0x2c,tracks[col].right-2);
                }
            }
        } else if(owner<0) {
            const auto before=screen.rect(at+0x10); auto after=before;
            if(before==ScreenRect{100,80,790,125})after=shell.subtitle();
            else if(before==ScreenRect{730,85,785,105})after=shell.anchor(before,LayoutAxis::trailing,LayoutAxis::fixed);
            else continue;
            commit.move(at,after);
        }
    }
    std::vector<std::pair<int,ScreenRect>> panels{{title,shell.title()},{tab_background,tab_bar},{tabs,tab_bar},{fields,body}};
    // Style 1 has no inset; the clauses' backing grid has 8px vertically.
    // Equal inner rectangles align corresponding rows. Each grid retains
    // the original independently managed scroll position.
    if(amounts>=0)panels.push_back({amounts,{body.left,body.top+8,body.right,body.bottom-8}});
    for(const auto& [i,box]:panels)commit.grid(screen.grid(i),box);
    commit.button_row(unsigned(footer),row,control_count);
}
}
