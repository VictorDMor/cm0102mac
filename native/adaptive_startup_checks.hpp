#include "adaptive_boot_checks.hpp"

// The capture starts after construction. Rebuild from the same cleared
// display in independent instances. The macOS text services used here
// need a live process, so do not fork around these calls.
void rebuild_startup(State& s, bool original) {
    constexpr unsigned entry = 0x10334550;
    s.budget = s.executed + 100000000;
    guest::Cpu c(s);
    c.set({{3, c.u32(c.toc(-0x7bb0) + 0x24)}, {4, 1}, {5, 0}});
    c.call(0x10719560, return_sentinel);
    auto& routes = setup_start_diagnostics(s);
    routes.original = original;
    const auto before = routes;
    c.call(entry, return_sentinel);
    const auto reached = [&](unsigned target, unsigned count) {
        const auto i = setup_start::Index::find(target);
        return routes.original_calls[i] - before.original_calls[i] == (original ? count : 0) &&
               routes.calls[i] - before.calls[i] == (original ? 0 : count) &&
               routes.returns[i] - before.returns[i] == (original ? 0 : count);
    };
    require(reached(entry, 1) && reached(0x10355cf0, 1) && reached(0x10355d30, 2), "Startup builder route");
}

// Initialized startup capture; no game creation, save loading or file actions.
void startup_builder(const char* path) {
    compare_boot(path);
    Temporary temp;
    initialize_new_screens(temp.path / "Screens.plist"); select_new_screens(true);
    const std::array canvases{GuiCanvas{800,600}, GuiCanvas{801,601}, GuiCanvas{800,900},
                             GuiCanvas{1440,600}, GuiCanvas{1280,900}, GuiCanvas{1440,900}, GuiCanvas{3200,1800}};
    unsigned available_hits = 0, unavailable = 0;
    for (bool rebuild : {false,true}) for (auto canvas : canvases) {
        struct Imports final : CodeFragmentBoundaryObserver {
            Clock clock;
            Imports() { clock.idle_input = true; }
            void enter(const State&, std::uint32_t, bool) override {}
            void leave(State&, std::uint32_t, bool) override {}
            bool import_fixture(State& s, const char* name) override {
                if (std::string_view(name) != "CarbonLib::FSMakeFSSpec") return clock.import_fixture(s,name);
                s.wr<4>(12,std::uint32_t(-43)); s.pc = s.r<4>(4128); return true;
            }
        } imports;
        const auto prepare = [&](Imports& services) {
            auto state = std::make_unique<State>();
            auto& s = *state;
            load_match_snapshot(s, path);
            s.code_fragment_observer = &services;
            guest::Cpu c(s);
            c.set(2, c.u32(c.sp()+0x14));
            c.put16(c.toc(-0x7bb0) + 0x2c58, 0);
            s.platform=std::make_shared<NativePlatform>(temp.path/"game",temp.path/"user",AudioMode::offline,EventMode::isolated);
            const auto scratch=allocate(s,32,true); world(s,scratch,scratch+16);
            require(s.platform->resize_gui_canvas(s,{801,601}) && s.platform->resize_gui_canvas(s,canvas),"Startup canvas allocation");
            return state;
        };
        auto state = prepare(imports);
        auto& s = *state;
        guest::Cpu c(s);
        const auto ui = c.toc(-0x7bb0);
        const auto history = c.u32(ui+0x10), display = c.u32(ui+0x24);
        require(history && display && c.u32(c.u32(history)) == 0x10334550 && !c.u32(ui+4),
                "Startup fixture must be the actual initialized screen without a career");
        const auto invoke = [&](unsigned entry, std::initializer_list<unsigned> args) {
            unsigned reg=3; for (auto arg:args) c.set(reg++,arg);
            s.budget=s.executed+100000000;
            try { c.call(entry,return_sentinel); }
            catch (const std::exception& error) {
                throw std::runtime_error("Startup entry="+hex_address(entry)+" pc="+hex_address(s.pc)+": "+error.what());
            }
            return c.r(3);
        };
        // One case with a save in the folder Retomar's Load lists (the preferences record + 0xc): the Continue card.
        // The benchmark save is linked, not copied; only its summary is read.
        std::filesystem::path linked;
        if (rebuild && canvas==GuiCanvas{1440,900}) {
            const auto folder=c.u32(c.toc(-0x7ac8))+0xc;   // the preferences' folder, as Retomar's Load lists
            std::string guest; for (unsigned k=0;k<255 && c.u8(folder+k);++k) guest+=char(c.u8(folder+k));
            const auto host=s.platform->guest_file_path(guest);
            require(host.has_value(),"Startup save folder has no host path");
            std::filesystem::create_directories(*host);
            const auto source=std::filesystem::path(path).parent_path().parent_path().parent_path()/"saves"/"Mac-Teste-Validado-Pos-Jogo.sav";
            require(std::filesystem::exists(source),"Startup Continue fixture save missing (.local/benchmarks/saves)");
            linked=*host/"Rosenborg Teste.sav";
            std::filesystem::remove(linked);
            std::filesystem::create_symlink(std::filesystem::absolute(source),linked);
        }
        if (rebuild) {
            Imports referenceImports;
            auto reference = prepare(referenceImports);
            cm::semantic_io_checks::Image(*reference).compare(s, "Startup input");
            rebuild_startup(*reference, true);
            rebuild_startup(s, false);
            cm::semantic_io_checks::Image(*reference).compare(s, "Startup result");
        }
        const auto grid=[display](unsigned i){return display+4+i*0xbf0;};
        const auto control=[display](unsigned i){return display+0xba864+i*0x17c;};
        const auto rect=[&](unsigned at){return ScreenRect{c.i32(at),c.i32(at+4),c.i32(at+8),c.i32(at+12)};};
        const auto refresh=[&] {
            for (unsigned i=0;i<c.u16(display+0x129da4);++i) {
                invoke(0x10714630,{grid(i)}); invoke(0x10714110,{grid(i),0});
            }
        };
        refresh();
        int body=-1,footer=-1;
        for (unsigned i=0;i<c.u16(display+0x129da4);++i) {
            if (rect(grid(i))==ScreenRect{110,145,780,535}) body=int(i);
            if ((rect(grid(i))==ScreenRect{100,555,790,590} || rect(grid(i))==ScreenLayout{canvas}.footer()) &&
                c.u8(grid(i)+0xbb0)==2 && c.u8(grid(i)+0xbb1)==1) footer=int(i);
        }
        require(body>=0 && footer>=0,"Startup choice/navigation grids missing");
        std::vector<unsigned> choices, navigation;
        const auto meanings=[&] {
            std::vector<std::uint8_t> result;
            for (unsigned i=0;i<c.u16(display+0x129da6);++i)
                for (auto [offset,size]:{std::pair{8u,8u},{0x20u,8u},{0x38u,20u},{0x68u,0x114u}}) {
                    const auto part=s.memory.copy_out(control(i)+offset,size);
                    result.insert(result.end(),part.begin(),part.end());
                }
            return result;
        };
        for (unsigned i=0;i<c.u16(display+0x129da6);++i) {
            if (c.i16(control(i)+0x72)==body) choices.push_back(i);
            if (c.i16(control(i)+0x72)==footer) navigation.push_back(i);
        }
        require(choices.size()==9 && navigation.size()==2,"Startup fixture lost its nine choices or disabled footer");
        const auto before=meanings(), history_before=s.memory.copy_out(history,0x1fc), rng=random_state(s);
        const auto config=c.u32(c.toc(-0x7ac8));
        const auto config_before=s.memory.copy_out(config,0x130);
        const auto registers=s.registers;
        const auto unique=s.unique;
        const auto pc=s.pc, sp=c.sp();
        const auto stack=s.memory.copy_out(sp-0x8000,0x8100);
        require(adaptive_screen_available(s,0x10334550),"Startup gate incorrectly requires a loaded career");
        layout_built_screen(s,display,0x10334550);
        require(s.registers==registers && s.unique==unique && s.pc==pc &&
                s.memory.copy_out(sp-0x8000,0x8100)==stack,"Startup layout changed guest ABI/stack");
        require(meanings()==before,"Startup layout changed original text/styles/actions/owners");
        const auto panel=rect(grid(body));
        const bool card_expected=rebuild && canvas==GuiCanvas{1440,900};
        const auto g=start_screen::geometry(canvas,card_expected);
        if (!canvas.original()) {
            // Victor's plan (start_screen.hpp): the composition centred in the content, capped at 1200; the footer gone.
            const auto content=ScreenLayout{canvas}.content();
            require(panel==g.area && g.area.width()<=1200 && g.area.left>=content.left && g.area.right<=content.right &&
                    g.area.top>=content.top && g.area.bottom<=content.bottom &&
                    std::abs((g.area.left-content.left)-(content.right-g.area.right))<=1,
                    ("Startup composition not centred and capped at "+std::to_string(canvas.width)+"x"+std::to_string(canvas.height)+
                     ": panel "+std::to_string(panel.left)+","+std::to_string(panel.top)+","+std::to_string(panel.right)+","+std::to_string(panel.bottom)+
                     " area "+std::to_string(g.area.left)+","+std::to_string(g.area.top)+","+std::to_string(g.area.right)+","+std::to_string(g.area.bottom)+
                     " content "+std::to_string(content.left)+","+std::to_string(content.top)+","+std::to_string(content.right)+","+std::to_string(content.bottom)).c_str());
            require(rect(grid(footer))==ScreenRect{0,0,0,0},"Startup's disabled footer was not hidden");
            require(g.new_game.width()==g.resume.width() && g.new_game.left==g.area.left && g.resume.bottom==g.area.bottom &&
                    g.new_game.height()>=2*g.buttons[0].height() && g.labels[0].left>g.new_game.right,
                    "Startup hero column is not the primary pair, larger, beside the side column");
            for (unsigned k=0;k<8;++k)
                require(g.buttons[k].width()>=150 && g.buttons[k].left>=g.labels[0].left && g.buttons[k].right<=g.area.right &&
                        g.buttons[k].top>g.labels[k<2?0:k<5?1:2].bottom-1,"Startup side buttons out of their sections");
        } else require(panel==ScreenRect{110,145,780,535} && c.u8(grid(body)+0xbb1)==6,"Original startup geometry changed");
        const auto hit=[&](int x,int y) {
            c.put32(c.toc(-0x5c10),x); c.put32(c.toc(-0x5c14),y);
            c.put8(c.toc(-0x7bac),1); c.put8(c.toc(-0x5c0c),0);
            return std::int16_t(invoke(c.u8(display)==1?0x1071aa10:0x1071a280,{display}));
        };
        for (unsigned i=0;i<choices.size();++i) {
            const auto at=control(choices[i]); const auto box=rect(at+0x10);
            require(box.left>=panel.left && box.right<=panel.right && box.top>=panel.top && box.bottom<=panel.bottom,
                "Startup control escaped its visible panel");
            if (!canvas.original())
                require(box==start_screen::choice_box(g,start_screen::choice_at(c.i32(at+0x20),c.i32(at+0x24))) &&
                        (!c.u32(at+8) || c.u32(at+8)==start_screen::choice_at(c.i32(at+0x20),c.i32(at+0x24))),
                        "Startup choice is not in its slot");
            const auto selected=hit((box.left+box.right)/2,(box.top+box.bottom)/2);
            require(selected==std::int16_t(choices[i]),("Original picker missed a resized startup choice: action "+std::to_string(c.u32(at+8))+
                " box "+std::to_string(box.left)+","+std::to_string(box.top)+","+std::to_string(box.right)+","+std::to_string(box.bottom)+
                " got "+std::to_string(selected)+" at "+std::to_string(canvas.width)+"x"+std::to_string(canvas.height)+(rebuild?" rebuilt":"")).c_str());
            if (c.u32(at+8)) ++available_hits;
            else ++unavailable; // Original disabled choices retain action zero.
        }
        for (auto index:navigation) require(!c.u32(control(index)+8),"Fresh startup navigation became actionable");
        if (!canvas.original()) {
            // The host's additions: the three section labels, the competition editor in its Manage slot, the card.
            const auto count_before=c.u16(display+0x129da6);
            competition_editor_after_build(s,0x10334550);
            start_screen::start_screen_after_build(s,0x10334550);
            refresh();
            int labels=0,editor=-1,card=-1;
            for (unsigned i=count_before>0?0:0;i<c.u16(display+0x129da6);++i) {
                if (c.i16(control(i)+0x72)>=0) continue;
                const auto box=rect(control(i)+0x10);
                if (box==g.labels[0] || box==g.labels[1] || box==g.labels[2]) ++labels;
                if (c.u32(control(i)+8)==0x7100) editor=int(i);
                if (c.u32(control(i)+8)==0x7101) card=int(i);
            }
            require(labels==3,"Startup section labels missing");
            require(editor>=0 && rect(control(editor)+0x10)==g.buttons[start_screen::editor_slot] &&
                    hit((g.buttons[start_screen::editor_slot].left+g.buttons[start_screen::editor_slot].right)/2,
                        (g.buttons[start_screen::editor_slot].top+g.buttons[start_screen::editor_slot].bottom)/2)==editor,
                    "The competition editor's button is not in its Manage slot");
            require((card>=0)==card_expected,"Startup Continue card shown without a save, or missing with one");
            if (card>=0) {
                std::string text; for (unsigned k=0;k<200 && c.u8(control(card)+0x78+k);++k) text+=char(c.u8(control(card)+0x78+k));
                require(rect(control(card)+0x10)==g.continue_card && text.find("Rosenborg Teste")!=std::string::npos,
                        "Startup Continue card not in the hero column or not naming the newest save");
                const auto box=g.continue_card;
                require(hit((box.left+box.right)/2,(box.top+box.bottom)/2)==card,"Original picker missed the Continue card");
                // Its click reaches the original handler as Retomar Jogo Gravado; the Load dialog then opens on the save
                // and its Load button is pressed once, at the dialog's first boundary.
                const auto remapped=start_screen::remap_click(s,0x10334940,std::int16_t(card));
                require(remapped && c.u32(control(*remapped)+8)==3,"Continue did not become Retomar Jogo Gravado");
                require(!start_screen::continue_boundary(0x10334940),"Continue pressed something on the start screen");
                const auto name=c.sp()-0x2000;
                for (unsigned k=0;k<0x1f;++k) c.put8(name+k,0);
                start_screen::continue_load(c,name,1);   // Save: not a Continue's dialog
                require(!c.u8(name),"Continue named a Save dialog");
                require(!start_screen::remap_click(s,0x10334940,std::int16_t(choices[0])),"An original choice was remapped");
                start_screen::remap_click(s,0x10334940,std::int16_t(card));
                start_screen::continue_load(c,name,0);
                std::string named; for (unsigned k=0;k<0x1f && c.u8(name+k);++k) named+=char(c.u8(name+k));
                require(named=="Rosenborg Teste","Continue's Load dialog did not open on the newest save");
                require(start_screen::continue_boundary(0x100ee9d0) && !start_screen::continue_boundary(0x100ee9d0),
                        "Continue did not press Load exactly once");
                start_screen::remap_click(s,0x10334940,std::int16_t(card));
                require(!start_screen::continue_boundary(0x10036f10) && !start_screen::continue_boundary(0x100ee9d0),
                        "A Continue that reached another screen was kept");
            }
        }
        if (!linked.empty()) std::filesystem::remove(linked);
        require(s.memory.copy_out(history,0x1fc)==history_before && s.memory.copy_out(config,0x130)==config_before &&
                random_state(s)==rng && !c.u32(ui+4),"Startup presentation/input changed config/history/RNG or created a career");
        if (rebuild && !canvas.original()) {
            bool outer=false,menu=false;
            for (unsigned i=0;i<c.u16(display+0x129da4);++i) {
                const auto box=rect(grid(i));
                outer |= box==ScreenRect{0,0,89,canvas.height-1};
                menu |= box==ScreenRect{5,10,85,canvas.height-10};
            }
            require(outer && menu,"Startup sidebar did not inherit adaptive chrome");
        }
        const auto gui=s.memory.copy_out(display,0x130000);
        for (unsigned variant=0;variant<4;++variant) {
            if (variant==0) c.put32(history+0x14,1);
            if (variant==1) c.put32(ui+0x2c64,1);
            if (variant==2) c.put16(ui+0x2c58,1);
            if (variant==3) select_new_screens(false);
            require(!adaptive_screen_available(s,0x10334550),"Startup accepted first-run/network/nested/classic context");
            layout_built_screen(s,display,0x10334550);
            require(s.memory.copy_out(display,0x130000)==gui,"Startup fallback changed the original controls");
            c.put32(history+0x14,0); c.put32(ui+0x2c64,0); c.put16(ui+0x2c58,0); select_new_screens(true);
        }
        if (!canvas.original()) {
            select_new_screens(false);
            require(s.platform->request_adaptive_screen(0x10334550),"Startup Off did not request the classic canvas");
            invoke(0x10719560,{display,1,0}); s.platform->apply_adaptive_screen(s,display);
            require(gui_canvas(s).original(),"Startup Off failed to restore the original canvas");
            invoke(0x10334550,{});
            layout_built_screen(s,display,0x10334550);
            require(rect(grid(body))==ScreenRect{110,145,780,535},"Startup Off failed to restore original menu bounds");
            select_new_screens(true);
        }
    }
    require(available_hits && unavailable,"Startup check did not cover enabled and unavailable choices");
    initialize_new_screens();
    std::cout<<"Adaptive startup original actions/text/styles, choice hits, disabled entries, chrome, fallback and ABI/RNG passed\n";
}
