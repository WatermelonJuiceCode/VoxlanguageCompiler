#ifndef PARSER_H
#define PARSER_H

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <map>
#include <functional>
#include <cctype>

#include "lexer.h"
#include "token.h"
#include "exception.h"
#include "variables.h"
#include "AstNodes.h"

class Parser{
public:
    Parser(std::vector<Token> tokens, std::string text, std::string fileName,
        std::string baseDir = "",
        std::set<std::string>* importedModules = nullptr,
        std::vector<std::string> searchDirs = {})
        : _tokens(std::move(tokens)),
        _fileName(std::move(fileName)),
        _text(std::move(text)),
        _baseDir(std::move(baseDir)),
        _searchDirs(std::move(searchDirs)),
        _pos(0) {
        // ??Parser?importedModules?Parser ?
        _isTopLevel = (importedModules == nullptr);
        if (importedModules) _importedModules = *importedModules;
        for (const auto& e : exceptions) _knownExceptions.insert(e);
        // ?Exception ?vox::Exception ?raise / catch / is?
        //   ?variables.cpp ?exceptions ?ExceptionKind
        //   ?Parser ?
        _knownExceptions.insert("Exception");
        _knownExceptions.insert("NullReferenceException");
    }
    
    // ?class ?_knownClasses?
    // ??A ?B"?
    void prescanClassNames(){
        int savedPos = _pos;
        _pos = 0;
        while (!check(TokenType::END)){
            if (check(TokenType::KwClass) || check(TokenType::KwInterface)){
                bool isIface = check(TokenType::KwInterface);
                advance();
                if (check(TokenType::Identifier)){
                    if (isIface) {
                        _knownInterfaces.insert(current().value);
                    } else {
                        _knownClasses.insert(current().value);
                    }
                    advance();
                }
            } else {
                advance();
            }
        }
        _pos = savedPos;
    }

    AstNodePtr parse(){
        auto program = std::make_shared<ProgramNode>();
        _topLevelProgram = program;

        program->sourceFile = _fileName;
        program->sourceText = _text;

        // ????parse ??
        //   ?new ?/ foreach ?/ friend no-op?
        //   ?1~3 1?/ ?/ ?/ link?
        //   ???
        //   ?4 ?
        _errors.clear();
        _warnings.clear();
        _warnLocs.clear();
        _errLocs.clear();

        _parseVarTypes.clear();
        _varDeclLine.clear();
        _varUsed.clear();

        _constraintStack.clear();
        _constraintStack.push_back({});   // ??

        prescanClassNames();      

        while (!check(TokenType::END)){
            if (check(TokenType::KwPrivate)){
                advance();
                _nextDeclPrivate = true;
                continue;
            }
            if (check(TokenType::KwPublic)){
                // ??public?public?
                advance();
                _nextDeclPrivate = false;
                continue;
            }
            if (check(TokenType::At)){
                auto attrs = parseAttributes();
                
                // ??modify
                bool hasModify = false;
                if (check(TokenType::KwModify)) {
                    hasModify = true;
                    advance();
                }

                if (check(TokenType::KwClass)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->attributes = std::move(attrs);
                    program->add(cls);
                } else if (check(TokenType::KwStruct)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->attributes = std::move(attrs);
                    cls->isStruct = true;
                    program->add(cls);
                } else if (startsDeclaration()){
                    AstNodePtr decl = parseDeclaration();
                    
                    if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(decl)) {
                        fn->attributes = std::move(attrs);
                        fn->isModify = hasModify;
                    }
                    // ??@reactive 
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)) {
                        for (const auto& attr : attrs) {
                            if (attr.name == "reactive") var->isReactive = true;
                        }
                    }
                    
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        registerTopLevelVariable(var);
                    }
                    program->add(decl);
                    if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        program->add(std::make_shared<SemicolonNode>());
                    }
                } else if (check(TokenType::Identifier) || check(TokenType::KwAwait) || check(TokenType::KwDelete) || check(TokenType::KwNew)){
                    program->add(parseExpressionStatement());
                } else if (check(TokenType::KwInterface)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass(true));
                    cls->attributes = std::move(attrs);
                    cls->isInterface = true;
                    program->add(cls);
                } else {
                    raise(EX_SYNTAX, "Expected declaration after attributes", current().line);
                }
            } else if (check(TokenType::KwModify)){
                advance(); // ?modify ?
                if (startsDeclaration()){
                    AstNodePtr decl = parseDeclaration();

                    if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(decl)) {
                        fn->isModify = true;
                    }

                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        registerTopLevelVariable(var);
                    }
                    program->add(decl);
                    if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        program->add(std::make_shared<SemicolonNode>());
                    }
                } else {
                    raise(EX_SYNTAX, "Expected function declaration after 'modify'", current().line);
                }
            } else if (check(TokenType::KwTemplate)){
                auto tmplParams = parseTemplatePrefix();

                if (check(TokenType::KwClass)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->templateParams = std::move(tmplParams);
                    program->add(cls);
                } else if (check(TokenType::KwStruct)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->isStruct = true;
                    cls->templateParams = std::move(tmplParams);
                    program->add(cls);
                } else if (startsDeclaration()){
                    AstNodePtr decl = parseDeclaration();
                    if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(decl)){
                        fn->templateParams = std::move(tmplParams);
                    }
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        registerTopLevelVariable(var);
                    }
                    program->add(decl);
                    if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        program->add(std::make_shared<SemicolonNode>());
                    }
                } else {
                    raise(EX_SYNTAX,
                          "Expected class, struct, or function after 'template<...>'",
                          current().line);
                }
            } else if (check(TokenType::Using)){
                parseUsing(program);
            } else if (check(TokenType::KwFrom)){
                parseFrom(program);
            } else if (check(TokenType::KwRaise)){
                program->add(parseRaise());
            } else if (check(TokenType::KwCanAppend)){
                int ln = current().line;
                advance();
                if (!check(TokenType::KwClass)){
                    raise(EX_SYNTAX, "Expected 'class' after 'CanAppend'", ln);
                }
                auto cls = std::dynamic_pointer_cast<ClassNode>(
                    parseClass(false, true, false));
                program->add(cls);
            } else if (check(TokenType::KwAppend)){
                int ln = current().line;
                advance();                                 // ?Append
                if (!check(TokenType::KwClass)){
                    raise(EX_SYNTAX, "Expected 'class' after 'Append'", ln);
                }
                auto cls = std::dynamic_pointer_cast<ClassNode>(
                    parseClass(false, false, true));
                program->add(cls);
            } else if (check(TokenType::KwAbstract)){
                int ln = current().line;
                advance();
                if (!check(TokenType::KwClass)){
                    raise(EX_SYNTAX,
                          "Expected 'class' after 'abstract'", ln);
                }
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                cls->isAbstract = true;
                program->add(cls);
            } else if (check(TokenType::KwClass)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                program->add(cls);
            } else if (check(TokenType::KwStruct)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                cls->isStruct = true;
                program->add(cls);
            } else if (check(TokenType::KwInterface)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass(true));
                cls->isInterface = true;
                program->add(cls);
            } else if (check(TokenType::KwNamespace)){
                program->add(parseNamespace());
            } else if (check(TokenType::KwExtern)){
                program->add(parseExtern());
            } else if (check(TokenType::KwFor)){
                program->add(parseFor());
            } else if (check(TokenType::KwForeach)){
                program->add(parseForeach());
            } else if (check(TokenType::KwIf)){
                program->add(parseIf());
            } else if (check(TokenType::KwWhile)){
                program->add(parseWhile());
            } else if (check(TokenType::KwDo)){
                program->add(parseDoWhile());
            } else if (check(TokenType::KwTry)){
                program->add(parseTry());
            } else if (check(TokenType::KwSwitch)){
                program->add(parseSwitch());
            } else if (check(TokenType::KwWith)){          // ?
                program->add(parseWith());
            } else if (check(TokenType::KwSignal)){
                program->add(parseSignal());
            } else if (check(TokenType::KwBreak)){
                int ln = current().line;   // ?
                advance();
                eat(TokenType::Semicolon);
                program->add(std::make_shared<BreakNode>(ln));
            } else if (check(TokenType::KwContinue)){
                int ln = current().line;   // ?
                advance();
                eat(TokenType::Semicolon);
                program->add(std::make_shared<ContinueNode>(ln));
            } else if (check(TokenType::KwEnum)){
                program->add(parseEnum());
            } else if (startsDeclaration()){
                AstNodePtr decl = parseDeclaration();
                if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                    registerTopLevelVariable(var);

                    for (const auto& name : var->names){
                        _parseVarTypes[name] = var->typeName;
                        _varDeclLine[name] = var->line;
                    }
                }
                program->add(decl);
                if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                    program->add(std::make_shared<SemicolonNode>());
                }
            } else if (check(TokenType::KwReturn)){
                int retLine = current().line;
                advance();
                AstNodePtr expr = nullptr;
                if (!check(TokenType::Semicolon)) {
                    expr = parseExpression();
                }
                eat(TokenType::Semicolon);
                auto ret = std::make_shared<ReturnNode>(expr, retLine);
                ret->inMain = true; // ??main ?return
                program->add(ret);
            } else if (check(TokenType::Identifier) || check(TokenType::KwDelete) || check(TokenType::KwNew)){
                program->add(parseExpressionStatement());
            } else {
                raise(EX_SYNTAX,
                    "Expected declaration, assignment, expression, class, or 'using', "
                    "but encountered '" + tokenTypeName(current().type) + "'",
                    current().line);
            }
        }

        program->add(std::make_shared<EndNode>());

        collectNewSignatures(program);
        for (const auto& stmt : program->statements){
            resolveCalls(stmt);
        }

        // ??
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                std::set<std::string> sigNames;
                std::map<std::string, std::vector<Param>> sigParams;

                for (const auto& sig : cls->signals){
                    sigNames.insert(sig.name);
                    sigParams[sig.name] = sig.params;
                }

                _classSignals[cls->name] = std::move(sigNames);
                _classSignalParams[cls->name] = std::move(sigParams);
            }
        }

        // ??
        for (int pass = 0; pass < 2; ++pass){
            for (const auto& stmt : program->statements){
                if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                    for (const auto& base : cls->bases){
                        std::string shortBase = base;
                        auto p = shortBase.rfind("::");

                        if (p != std::string::npos){
                            shortBase = shortBase.substr(p + 2);
                        }

                        auto baseSignals = _classSignals.find(shortBase);
                        if (baseSignals != _classSignals.end()){
                            for (const auto& signalName : baseSignals->second){
                                _classSignals[cls->name].insert(signalName);
                            }
                        }

                        auto baseSignalParams = _classSignalParams.find(shortBase);
                        if (baseSignalParams != _classSignalParams.end()){
                            auto& currentParams = _classSignalParams[cls->name];

                            for (const auto& kv : baseSignalParams->second){
                                if (currentParams.count(kv.first) == 0){
                                    currentParams[kv.first] = kv.second;
                                }
                            }
                        }
                    }
                }
            }
        }

        // ??subscribesToParams
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                auto classSignalIt = _classSignalParams.find(cls->name);

                for (auto& m : cls->methods){
                    // ?parse() ?
                    m.subscribesToParams.clear();

                    for (const auto& shortName : m.subscribesToShort){
                        std::vector<Param> sigParams;

                        if (classSignalIt != _classSignalParams.end()){
                            auto signalIt = classSignalIt->second.find(shortName);

                            if (signalIt != classSignalIt->second.end()){
                                sigParams = signalIt->second;
                            }
                        }

                        m.subscribesToParams.push_back(std::move(sigParams));
                    }
                }
            }
        }

        _semLoopDepth = 0;

        // ??+ ?
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                std::set<std::string> sigNames;
                std::map<std::string, std::vector<Param>> sigParams;
                for (const auto& sig : cls->signals){
                    sigNames.insert(sig.name);
                    sigParams[sig.name] = sig.params;
                }
                _classSignals[cls->name] = sigNames;
                _classSignalParams[cls->name] = std::move(sigParams);
            }
        }
        // ?
        for (int pass = 0; pass < 2; ++pass){
            for (const auto& stmt : program->statements){
                if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                    for (const auto& base : cls->bases){
                        std::string shortBase = base;
                        auto p = shortBase.rfind("::");
                        if (p != std::string::npos) shortBase = shortBase.substr(p + 2);
                        if (_classSignals.count(shortBase) > 0){
                            for (const auto& sn : _classSignals[shortBase]){
                                _classSignals[cls->name].insert(sn);
                            }
                        }
                        if (_classSignalParams.count(shortBase) > 0){
                            for (const auto& kv : _classSignalParams[shortBase]){
                                if (_classSignalParams[cls->name].count(kv.first) == 0){
                                    _classSignalParams[cls->name][kv.first] = kv.second;
                                }
                            }
                        }
                    }
                }
            }
        }

        // ??subscribesToParams
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                for (auto& m : cls->methods){
                    for (const auto& shortName : m.subscribesToShort){
                        std::vector<Param> sigParams;
                        if (_classSignalParams.count(cls->name) > 0 &&
                            _classSignalParams[cls->name].count(shortName) > 0){
                            sigParams = _classSignalParams[cls->name][shortName];
                        }
                        m.subscribesToParams.push_back(std::move(sigParams));
                    }
                }
            }
        }

        // ??
        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;
                fn->resolvedTargets.clear();
                fn->resolvedOrders.clear();
                for (std::size_t si = 0; si < fn->subscribesTo.size(); ++si){
                    const auto& sigName = fn->subscribesTo[si];
                    std::string target;
                    auto dotPos = sigName.find('.');
                    if (dotPos != std::string::npos){
                        std::string first = sigName.substr(0, dotPos);
                        if (_globalVarNames.count(first) > 0){
                            target = "vox_g_" + first + sigName.substr(dotPos);
                        } else {
                            auto it = _namespaceAliases.find(first);
                            if (it != _namespaceAliases.end()){
                                target = it->second + "::" +
                                         sigName.substr(dotPos + 1);
                            } else {
                                target = sigName;
                            }
                        }
                    } else {
                        target = sigName;
                    }
                    fn->resolvedTargets.push_back(std::move(target));
                    fn->resolvedOrders.push_back(si < fn->subscribesToOrders.size() ? fn->subscribesToOrders[si] : 0);
                }
            }
        }

        _semLoopDepth = 0;
        _semSwitchDepth = 0;
        _semCurrentReturnType.clear();
        _nsDepth = 0;

        // ???
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (cls->isAbstract || cls->isInterface){
                    vox_abstract_classes().insert(cls->name);
                }
            }
        }

        // ??const ?typeCheckStmt ?
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                std::set<std::string> cf;
                for (const auto& f : cls->fields){
                    if (f.isConst && !f.isStatic){
                        cf.insert(f.name);
                    }
                }
                if (!cf.empty()){
                    _classConstFields[cls->name] = cf;
                }
            }
        }

        // ??modify ?
        std::function<void(const AstNodePtr&)> collectModifyFns = [&](const AstNodePtr& node) {
            if (!node) return;
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)) {
                if (fn->isModify) {
                    _modifyFunctions.insert(fn->name); // ?
                }
            }
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
                for (const auto& s : ns->statements) collectModifyFns(s);
            }
        };
        for (const auto& stmt : program->statements) collectModifyFns(stmt);

        // ??append ?+ ?_appendMethods
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (!cls->isAppend) continue;
                for (const auto& m : cls->methods){
                    auto cmIt = _classMembers.find(cls->name);
                    if (cmIt != _classMembers.end() && cmIt->second.count(m.name)){
                        throwAtLine(EX_NAME,
                              "Append method '" + cls->name + "." + m.name +
                              "()' conflicts with a member of the original class "
                              "(cannot override; only subclasses can override)",
                              m.line);
                    }
                    auto& sigList = _appendMethods[cls->name][m.name];
                    for (const auto& existing : sigList){
                        if (sameSignature(existing, m.params)){
                            throwAtLine(EX_NAME,
                                  "Append method '" + cls->name + "." + m.name +
                                  "()' with the same signature is already defined",
                                  m.line);
                        }
                    }
                    sigList.push_back(m.params);
                }
            }
        }

        // ??friend eCheck 
        for (const auto& stmt : program->statements){
            if (auto hostCls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (hostCls->isAppend || hostCls->isInterface) continue;
                if (!_canAppendClasses.count(hostCls->name)) continue;   // ?CanAppend ?
                if (_appendFriendInfo.count(hostCls->name)) continue;
                AppendFriendInfo info;
                info.allowAll = hostCls->allowAppendFriend;
                info.perms = hostCls->appendFriendPermissions;
                auto wc = info.perms.find("*");
                if (wc != info.perms.end()) { info.hasWildcardPerm = true; info.wildcardPerm = wc->second; }

                // ?+ ?public/private?
                std::set<std::string> hostMemberNames;
                for (const auto& f : hostCls->fields) hostMemberNames.insert(f.name);
                for (const auto& m : hostCls->methods) hostMemberNames.insert(m.name);

                // ?Append ?
                std::set<std::string> appendMethodNames;
                for (const auto& stmt2 : program->statements){
                    if (auto ac = std::dynamic_pointer_cast<ClassNode>(stmt2)){
                        if (ac->isAppend && ac->name == hostCls->name){
                            for (const auto& m : ac->methods) appendMethodNames.insert(m.name);
                        }
                    }
                }

                // ?
                for (const auto& nm : hostCls->appendFriendMethods){
                    if (appendMethodNames.count(nm)){
                        info.methodFriends.insert(nm);       // Append ?
                    } else if (hostMemberNames.count(nm)){
                        info.memberFriends.insert(nm);       // ??
                    } else {
                        auto loc = hostCls->appendFriendLocations.find(nm);
                        int friendLine = loc != hostCls->appendFriendLocations.end()
                                       ? loc->second.first : hostCls->line;
                        int friendCol = loc != hostCls->appendFriendLocations.end()
                                      ? loc->second.second : inferCol(friendLine, nm);

                        warn(friendLine,
                             "friend '" + nm + "' in class '" + hostCls->name +
                             "' names neither a member nor an Append method -- it's a no-op",
                             friendCol,
                             static_cast<int>(nm.size()));
                    }
                }
                _appendFriendInfo[hostCls->name] = std::move(info);
            }
        }

        // ??
        for (const auto& stmt : program->statements){
            checkAllMagicMethods(stmt);
        }

        // ??
        for (const auto& stmt : program->statements){
            checkUnreachable(stmt);
        }

        // ??AST ?
        _varUsed.clear();
        for (const auto& stmt : program->statements) {
            collectUsedVariableNames(stmt);
        }

        // ??
        emitUnusedVarWarnings();           // ??_varUsed ?name?

        // ??1?void ?/ lambda / ?
        for (const auto& stmt : program->statements){
            checkReturnStatements(stmt);
        }

        // ??2?
        checkTopLevelVarDuplicates(program);
        checkTopLevelClassDuplicates(program);
        checkFunctionOverloadDuplicates(program);
        
        // ??3?body?extern???
        checkUndeclaredFunctionCalls(program);
        warnUnusedDeclarations(program);

        // ??4?/ ?
        //   ??_warnings.clear() / _warnLocs.clear() ?
        //      ?parse() 
        //      S?push ?link / unused ]17?

        // ? AST ?
        //   ?Parser 117?parse()?Parser ?
        //   ?inlineFile() ?_classMembers?
        collectMembers(program, "");

        _chkScopes.clear();
        _chkScopes.push_back({});

        for (const auto& stmt : program->statements){
            if (auto vd =
                    std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                for (const auto& name : vd->names){
                    chkDeclare(name, vd->typeName);
                }
            }
        }

        for (const auto& stmt : program->statements){
            checkExprTypes(stmt);
        }

        _chkScopes.clear();


        // ??interface ?
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                for (std::size_t i = 0; i < cls->bases.size(); ++i){
                    bool isIface = (i < cls->baseIsInterface.size())
                                   ? cls->baseIsInterface[i] : false;
                    if (!isIface){
                        _classBaseMap[cls->name] = cls->bases[i];
                        break;
                    }
                }
            }
        }
        // Automatic virtual inheritance for diamonds: if a class is reachable
        // more than once from a derived class, every user-class edge leading
        // into that duplicated ancestor is emitted as `virtual public`. This
        // follows C++ virtual-base semantics and leaves single inheritance and
        // interface (`virtual public` interface) behavior unchanged.
        {
            auto shortBaseName = [](std::string b){
                while (!b.empty() && (b.back() == '?' || b.back() == '&')) b.pop_back();
                auto lt = b.find('<');
                if (lt != std::string::npos) b = b.substr(0, lt);
                auto p = b.rfind("::");
                if (p != std::string::npos) b = b.substr(p + 2);
                auto d = b.rfind('.');
                if (d != std::string::npos) b = b.substr(d + 1);
                return b;
            };
            std::set<std::string> duplicatedAncestors;
            for (const auto& kv : _classBaseLists) {
                std::map<std::string,int> hits;
                std::function<void(const std::string&,int)> walk =
                    [&](const std::string& cur, int depth) {
                        if (depth > 48) return;
                        auto it = _classBaseLists.find(cur);
                        if (it == _classBaseLists.end()) return;
                        for (const auto& b : it->second) {
                            std::string sb = shortBaseName(b);
                            if (sb.empty() || sb == kv.first) continue;
                            int n = ++hits[sb];
                            if (n > 1) duplicatedAncestors.insert(sb);
                            walk(sb, depth + 1);
                        }
                    };
                walk(kv.first, 0);
            }
            if (!duplicatedAncestors.empty()) {
                std::function<void(const AstNodePtr&)> markVirt =
                    [&](const AstNodePtr& node) {
                        if (!node) return;
                        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)) {
                            cls->baseIsVirtual.assign(cls->bases.size(), false);
                            for (std::size_t i = 0; i < cls->bases.size(); ++i) {
                                bool isIface = (i < cls->baseIsInterface.size()) ?
                                               cls->baseIsInterface[i] : false;
                                if (!isIface && duplicatedAncestors.count(shortBaseName(cls->bases[i])))
                                    cls->baseIsVirtual[i] = true;
                            }
                            return;
                        }
                        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
                            for (const auto& s : ns->statements) markVirt(s);
                        }
                    };
                for (const auto& stmt : program->statements) markVirt(stmt);
            }
        }

        // ??interface / abstract  namespace?+ ?key?
        {
            std::function<void(const AstNodePtr&, const std::string&)>
                collectIfacesAndAbstracts =
                [&](const AstNodePtr& n, const std::string& nsPrefix){
                    if (!n) return;
                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(n)){
                        std::string fullKey = nsPrefix.empty()
                                            ? cls->name
                                            : (nsPrefix + "::" + cls->name);

                        // --- interface ?---
                        if (cls->isInterface){
                            std::set<std::string> ms;
                            for (const auto& m : cls->methods){
                                ms.insert(m.name);
                            }
                            _interfaceMethods[fullKey] = ms;
                            if (!_interfaceMethods.count(cls->name)){
                                _interfaceMethods[cls->name] = ms;   // ?
                            }
                        }

                        // --- abstract ?---
                        {
                            std::set<std::string> ms;
                            for (const auto& m : cls->methods){
                                if (m.isAbstract) ms.insert(m.name);
                            }
                            if (!ms.empty()){
                                _abstractClassMethods[fullKey] = ms;
                                if (!_abstractClassMethods.count(cls->name)){
                                    _abstractClassMethods[cls->name] = ms;
                                }
                            }
                        }
                        return;
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        std::string newPrefix = nsPrefix.empty()
                                              ? ns->name
                                              : (nsPrefix + "::" + ns->name);
                        for (const auto& s : ns->statements){
                            collectIfacesAndAbstracts(s, newPrefix);
                        }
                        return;
                    }
                };
            for (const auto& stmt : program->statements){
                collectIfacesAndAbstracts(stmt, "");
            }
        }

        // ??override?
        //   ?markAndCheckInterfaces / markAndCheckAbstractMethods ?
        //   ?isOverride=true
        {
            std::map<std::string, std::set<std::string>> classMethodsMap;
            std::map<std::string, std::vector<std::string>> classBasesMap;

            // ??ClassNode?namespace ?
            //   key ?
            //   -  "vox_mod_Code_window_screen::Screen"
            //   - ?`class Screen` ?
            std::function<void(const AstNodePtr&, const std::string&)> collectClassesRec =
                [&](const AstNodePtr& n, const std::string& nsPrefix){
                    if (!n) return;
                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(n)){
                        std::string fullKey = nsPrefix.empty()
                                            ? cls->name
                                            : (nsPrefix + "::" + cls->name);
                        for (const auto& m : cls->methods){
                            classMethodsMap[fullKey].insert(m.name);
                            classMethodsMap[cls->name].insert(m.name);   // ?
                        }
                        if (!cls->isAppend){
                            // ?class ?
                            classBasesMap[fullKey] = cls->bases;
                            if (!classBasesMap.count(cls->name)){
                                classBasesMap[cls->name] = cls->bases;
                            }
                        }
                        return;
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        std::string newPrefix = nsPrefix.empty()
                                              ? ns->name
                                              : (nsPrefix + "::" + ns->name);
                        for (const auto& s : ns->statements) collectClassesRec(s, newPrefix);
                        return;
                    }
                };
            for (const auto& stmt : program->statements){
                collectClassesRec(stmt, "");
            }

            std::function<bool(const std::string&, const std::string&)>
                hasMethodInBases =
                [&](const std::string& clsName, const std::string& methodName) -> bool {
                    auto bit = classBasesMap.find(clsName);
                    if (bit == classBasesMap.end()) return false;
                    for (const auto& base : bit->second){
                        // ??"::" ?"." ?
                        //   `vox_mod_Code_window::Screen` ?"Screen"
                        //   `screen.Screen`                ?"Screen"
                        std::string shortBase = base;
                        auto pc = shortBase.rfind("::");
                        auto pd = shortBase.rfind('.');
                        if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                            shortBase = shortBase.substr(pc + 2);
                        } else if (pd != std::string::npos){
                            shortBase = shortBase.substr(pd + 1);
                        }
                        // ?X11171 namespace ?class?
                        if (classMethodsMap.count(base) > 0 &&
                            classMethodsMap[base].count(methodName) > 0){
                            return true;
                        }
                        // 17?
                        if (classMethodsMap.count(shortBase) > 0 &&
                            classMethodsMap[shortBase].count(methodName) > 0){
                            return true;
                        }
                        if (hasMethodInBases(shortBase, methodName)) return true;
                    }
                    return false;
                };

            for (const auto& stmt : program->statements){
                if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                    for (const auto& m : cls->methods){
                        if (!m.isOverride) continue;
                        if (!hasMethodInBases(cls->name, m.name)){
                            throwAtLine(EX_TYPE,
                                  "method '" + cls->name + "." + m.name
                                  + "()' is marked 'override', but no method "
                                  "with that name exists in any base class (|-_-|)",
                                  m.line);
                        }
                    }
                }
            }
        }

        // ??interface + abstract ?+ ?override
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (cls->isInterface) { continue; }
                markAndCheckInterfaces(*cls);
                markAndCheckAbstractMethods(*cls);
            }
        }

        // ??Parser ?Code ?vox_cli_init ?
        // ??_userImportedCode portedModules ?
        if (_isTopLevel && !_userImportedCode){
            // ??
            int errLine = 1;
            for (const auto& t : _tokens){
                if (t.type == TokenType::END) break;
                if (t.line > 0){ errLine = t.line; break; }
            }
            throwAtLine(EX_SYNTAX,
                  "missing 'using Code;' -every Vox program must import "
                  "the standard library at the top of the file\n"
                  "  (hint: add 'using Code;' as the first line ^_^)",
                  errLine);
        }

        // ?11111T1?AST17?CallNode ?
        {
            std::function<void(const AstNodePtr&)> markSignals =
                [&](const AstNodePtr& node){
                    if (!node) return;

                    if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
                        std::string sigName;
                        if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                            sigName = v->name;
                        } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call->callee)){
                            sigName = pathTextOf(call->callee);
                        }

                        if (!sigName.empty()){
                            bool isSig = (_signalSignatures.count(sigName) > 0);

                            // ?"::" ?
                            if (!isSig){
                                auto p = sigName.rfind("::");
                                if (p != std::string::npos){
                                    isSig = (_signalSignatures.count(
                                                sigName.substr(p + 2)) > 0);
                                }
                            }
                            // ??'.' ?'::' s.e ?s::e?
                            if (!isSig && sigName.find('.') != std::string::npos){
                                std::string fullNs;
                                for (char c : sigName){
                                    if (c == '.') fullNs += "::";
                                    else          fullNs += c;
                                }
                                if (_signalSignatures.count(fullNs) > 0){
                                    isSig = true;
                                }
                            }
                            // ?alias
                            if (!isSig){
                                auto it = _namespaceAliases.find(sigName);
                                if (it != _namespaceAliases.end()){
                                    isSig = (_signalSignatures.count(it->second) > 0);
                                }
                            }
                            // ?alias ?
                            if (!isSig){
                                std::size_t dot = std::string::npos;
                                std::string head = sigName;
                                while ((dot = head.rfind('.')) != std::string::npos){
                                    std::string prefix = head.substr(0, dot);
                                    auto pit = _namespaceAliases.find(prefix);
                                    if (pit != _namespaceAliases.end()){
                                        std::string expanded = pit->second + "::" +
                                                               head.substr(dot + 1);
                                        isSig = (_signalSignatures.count(expanded) > 0);
                                        break;
                                    }
                                    head = prefix;
                                }
                            }

                            // ??
                            //   ?sigName ?'.' / "::"?
                            //   ?s.e ?e ???
                            //   ?s.e ?s::e ?11A1?
                            if (!isSig &&
                                sigName.find('.') == std::string::npos &&
                                sigName.find("::") == std::string::npos){
                                isSig = (_signalSignatures.count(sigName) > 0);
                            }   

                            if (isSig){
                                call->isSignalCall = true;
                            }
                        }
                    }

                    for (const auto& c : getChildren(node)){
                        markSignals(c);
                    }
                };

            for (const auto& stmt : program->statements){
                markSignals(stmt);
            }
        }

        // ??"var::sig" ?"var.sig"
        //   ?parseFunctionDeclaration ?_globalVarNames ?
        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;
                for (auto& sigName : fn->subscribesTo){
                    auto colonPos = sigName.find("::");
                    if (colonPos == std::string::npos) continue;
                    std::string first = sigName.substr(0, colonPos);
                    if (_globalVarNames.count(first) > 0){
                        // "character::e" ?"character.e"
                        sigName = first + "." + sigName.substr(colonPos + 2);
                    }
                }
            }
        }

        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;
                fn->resolvedTargets.clear();
                for (const auto& sigName : fn->subscribesTo){
                    std::string target;
                    auto dotPos = sigName.find('.');
                    if (dotPos != std::string::npos){
                        std::string first = sigName.substr(0, dotPos);
                        // ???
                        if (_globalVarNames.count(first) > 0){
                            target = "vox_g_" + sigName;
                            // "character.e" ?"vox_g_character.e"
                            target = "vox_g_" + first + sigName.substr(dotPos);
                        } else {
                            // namespace + signal
                            auto it = _namespaceAliases.find(first);
                            if (it != _namespaceAliases.end()){
                                target = it->second + "::" + sigName.substr(dotPos + 1);
                            } else {
                                target = sigName;   // 
                            }
                        }
                    } else {
                        // 
                        target = sigName;
                    }
                    fn->resolvedTargets.push_back(target);
                }
            }
        }

        // ??ref lambda ?
        {
            std::function<void(const AstNodePtr&)> processAllCaptures = [&](const AstNodePtr& node) {
                if (!node) return;
                if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)) {
                    if (!fn->isExtern && fn->body) processRefCapturesInBody(fn->body);
                } else if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)) {
                    for (auto& m : cls->methods) {
                        if (m.body && m.hasBody) processRefCapturesInBody(m.body);
                    }
                } else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
                    for (const auto& s : ns->statements) processAllCaptures(s);
                } else if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)) {
                    for (const auto& s : prog->statements) processAllCaptures(s);
                }
            };
            for (const auto& stmt : program->statements) {
                processAllCaptures(stmt);
            }
        }

        // ??Append ?friend
        for (const auto& stmt : program->statements){
            if (auto appendCls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (!appendCls->isAppend) continue;

                std::shared_ptr<ClassNode> hostCls;
                std::function<void(const AstNodePtr&)> findHost = [&](const AstNodePtr& n){
                    if (!n || hostCls) return;
                    if (auto c = std::dynamic_pointer_cast<ClassNode>(n)){
                        if (c->name == appendCls->name && !c->isAppend){ hostCls = c; return; }
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        for (const auto& s : ns->statements) findHost(s);
                    }
                };
                for (const auto& s : program->statements) findHost(s);
                if (!hostCls) continue;

                // ?friend ?friend * ?friend hp?Append ?friend
                bool hasFriend = hostCls->allowAppendFriend || !hostCls->appendFriendMethods.empty();
                if (!hasFriend) continue;

                for (const auto& m : appendCls->methods){
                    if (m.isCtor || m.isDtor) continue;
                    std::string rt = m.returnType.empty() ? "void" : mapTypeToC(m.returnType);
                    std::string sig = rt + " " + appendCls->name + "_" + m.name
                                    + "(" + mapTypeToC(appendCls->name) + "&";
                    for (const auto& p : m.params){
                        sig += ", " + mapTypeToC(p.type);
                        if (p.isRef) sig += "&";
                    }
                    sig += ")";
                    if (std::find(hostCls->friendDecls.begin(), hostCls->friendDecls.end(), sig) == hostCls->friendDecls.end()){
                        hostCls->friendDecls.push_back(sig);
                    }
                }
            }
        }

        // ??? ??shared_ptr
        //   ?`List<Screen>` ?`Meun` ?
        {
            std::function<void(const AstNodePtr&)> collectSubclassed =
                [&](const AstNodePtr& n){
                    if (!n) return;
                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(n)){
                        for (const auto& b : cls->bases){
                            std::string shortB = b;
                            auto pc = shortB.rfind("::");
                            auto pd = shortB.rfind('.');
                            if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                                shortB = shortB.substr(pc + 2);
                            } else if (pd != std::string::npos){
                                shortB = shortB.substr(pd + 1);
                            }
                            auto ltPos = shortB.find('<');
                            if (ltPos != std::string::npos) shortB = shortB.substr(0, ltPos);
                            if (!shortB.empty()) vox_has_subclasses().insert(shortB);
                        }
                        return;
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        for (const auto& s : ns->statements) collectSubclassed(s);
                        return;
                    }
                };
            for (const auto& stmt : program->statements) collectSubclassed(stmt);
        }

        // ??`is` ?
        //     {0:10}  ?Dict<int, int>    [0,10] ?List<int>
        //   7207?Dict<any, any>?tag X111is ?true
        {
            std::function<void(const AstNodePtr&)> materializeIs = [&](const AstNodePtr& n){
                if (!n) return;
                if (auto is = std::dynamic_pointer_cast<IsNode>(n)){
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(is->expr)){
                        if (ll->targetType.empty()){
                            std::string e = voxStaticElemType(ll->items);
                            if (!e.empty()) ll->targetType = "List<" + e + ">";
                        }
                    }
                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(is->expr)){
                        if (dl->targetType.empty()){
                            std::string k = voxStaticElemType(dl->keys);
                            std::string v = voxStaticElemType(dl->values);
                            if (!k.empty() && !v.empty()){
                                dl->targetType = "Dict<" + k + ", " + v + ">";
                            }
                        }
                    }
                }
                for (const auto& c : getChildren(n)) materializeIs(c);
            };
            for (const auto& stmt : program->statements) materializeIs(stmt);
        }

        // ??ns ?
        //   ?C++ ?
        reorderNamespaces(program);

        checkPrivateExposure(program);
        // ??/ from / 
        checkImportNameConflicts(program);
        return program;
    }

    bool isWarning = true;
    bool strictBinaryOps = false;

    // ?--keepgoing?
    bool keepGoing = false;
    const std::vector<std::string>& errors() const { return _errors; }   // ?false: ?'+' / '+=' ?
    // ?X111?-k 11?
    const std::vector<std::pair<int,int>>& warningLocs() const { return _warnLocs; }
    const std::vector<std::pair<int,int>>& errorLocs()   const { return _errLocs; }

    std::set<std::string> mutedWarnings;

    const std::vector<std::string>& warnings() const { return _warnings; }
    void typeCheckProgram(AstNodePtr ast) {
        auto program = std::dynamic_pointer_cast<ProgramNode>(ast);
        if (!program) return;

        const bool ownsRootScope = _typeScopeStack.empty();
        if (ownsRootScope) {
            _typeScopeStack.emplace_back(); _accessorScopeStack.emplace_back();
            _constScopeStack.emplace_back();

            // ???
            //   ?
            //     - 7 vox_g_xxx ??C++ ?'xxx was not declared'
            //     - lookupVarType() ?"?" ??optional?vox_opt_get()
            for (const auto& stmt : program->statements) {
                auto vd = std::dynamic_pointer_cast<VariableDeclNode>(stmt);
                if (!vd) continue;

                std::string actualType = vd->typeName;
                if (vd->isReactive) {
                    actualType = "Reactive<" + actualType + ">";
                }

                for (std::size_t vi = 0; vi < vd->names.size(); ++vi) {
                    const std::string& name = vd->names[vi];
                    _typeScopeStack[0][name] = actualType;
                    if (vd->isConst) {
                        _constScopeStack[0].insert(name);
                    }
                    if (vi < vd->accessors.size() && vd->accessors[vi]) {
                        _accessorScopeStack[0][name] = VarAccessBinding{
                            vd->accessors[vi], "", false, false
                        };
                    }
                }
            }
        }

        for (const auto& stmt : program->statements) {
            typeCheckStmt(stmt);
        }

        if (ownsRootScope) {
            _constScopeStack.pop_back();
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
        }
    }

    // ------------------------------------------------------------------
    // raise?*?*?
    //          (kind, msg, line)
    //          (kind, msg, line, col)
    //          (kind, msg, line, col, hint)
    // ------------------------------------------------------------------
    [[noreturn]] void raise(ExceptionKind kind, const std::string& msg, int line,
                            int col = -1,
                            const std::string& hint = "",
                            int len = -1)
    {
        if (line <= 0) line = (_pos < _tokens.size()) ? _tokens[_pos].line : 1;
        if (col  < 0)  col  = posColFor(line);
        if (len <= 0)  len  = posLenFor(line);

        throw CompileError(kind, msg, _fileName, getLine(line),
                           line, col, len, hint);
    }

    std::pair<int, int> findDiagnosticToken(const std::string& source, const std::string& token) const {
        if (source.empty() || token.empty()){
            return {0, 0};
        }

        std::size_t searchFrom = 0;

        while (searchFrom < source.size()){
            std::size_t pos = source.find(token, searchFrom);
            if (pos == std::string::npos){
                return {0, 0};
            }

            bool leftBoundary =
                pos == 0 ||
                !isIdentifierChar(source[pos - 1]);

            std::size_t end = pos + token.size();

            bool rightBoundary =
                end >= source.size() ||
                !isIdentifierChar(source[end]);

            if (leftBoundary && rightBoundary){
                return {
                    static_cast<int>(pos),
                    static_cast<int>(token.size())
                };
            }

            searchFrom = end;
        }

        return {0, 0};
    }

    static bool isIdentifierChar(char c) {
        return std::isalnum(
                   static_cast<unsigned char>(c))
            || c == '_'
            || c == ':'
            || c == '.';
    }

    std::pair<int, int> locateDiagnosticSpan(const std::string& message, int line) const {
        const std::string source = getLine(line);

        if (source.empty()){
            return {0, 1};
        }

        // ?
        std::vector<std::string> candidates;

        std::size_t pos = 0;
        while ((pos = message.find('\'', pos)) != std::string::npos){
            std::size_t end = message.find('\'', pos + 1);
            if (end == std::string::npos){
                break;
            }

            std::string word =
                message.substr(pos + 1, end - pos - 1);

            if (!word.empty() &&
                word.size() <= 128 &&
                word.find('\n') == std::string::npos &&
                word.find('\r') == std::string::npos){
                candidates.push_back(std::move(word));
            }

            pos = end + 1;
        }

        //  "Window" ?
        std::stable_sort(
            candidates.begin(),
            candidates.end(),
            [](const std::string& a, const std::string& b){
                return a.size() > b.size();
            }
        );

        for (const auto& candidate : candidates){
            auto span = findDiagnosticToken(source, candidate);
            if (span.second > 0){
                return span;
            }

            // ?::?.
            if (candidate.find("::") != std::string::npos){
                std::string sourceName;

                for (std::size_t i = 0; i < candidate.size(); ++i){
                    if (candidate[i] == ':' &&
                        i + 1 < candidate.size() &&
                        candidate[i + 1] == ':'){
                        sourceName.push_back('.');
                        ++i;
                    } else {
                        sourceName.push_back(candidate[i]);
                    }
                }

                span = findDiagnosticToken(source, sourceName);
                if (span.second > 0){
                    return span;
                }
            }
        }

        // ?
        // ?
        int begin = 0;
        while (begin < static_cast<int>(source.size()) &&
            (source[begin] == ' ' || source[begin] == '\t')){
            ++begin;
        }

        int length =
            static_cast<int>(source.size()) - begin;

        if (length <= 0){
            length = 1;
        }

        return {begin, length};
    }

    // ------------------------------------------------------------------
    // throwAtLineST arser ?
    //               needle ?
    // ------------------------------------------------------------------
    [[noreturn]] void throwAtLine(ExceptionKind kind, const std::string& msg, int line, const std::string& needle = "", int col = -1, int len = -1){
        std::string note;
        if (line <= 0){
            line = 1;
            note = "\n  (note: the AST node that failed carries no line info -"
                   "the real error is elsewhere in this file, the line above is "
                   "NOT the location)";
        }

        std::string source = getLine(line);

        if (col < 0){
            if (!needle.empty()){
                auto span = findDiagnosticToken(source, needle);
                if (span.second > 0){
                    col = span.first;
                    if (len <= 0){
                        len = span.second;
                    }
                }
            }

            if (col < 0){
                auto span = locateDiagnosticSpan(msg, line);
                col = span.first;
                if (len <= 0){
                    len = span.second;
                }
            }
        }

        if (col < 0){
            col = 0;
        }
        if (len <= 0){
            len = 1;
        }

        throw CompileError(kind, msg + note, _fileName, source,
                           line, col, len, "");
    }

    // col/len ?needle 1?
    [[noreturn]] void throwAtPos(ExceptionKind kind, const std::string& msg,
                             int line, int col, int len = 1){
        throwAtLine(kind, msg, line, "", col, len);
    }

    [[noreturn]] void throwTypeMismatch( const std::string& actual, const std::string& expected, int line, int col, int len) const {
        throw CompileError(
            EX_TYPE,
            "cannot assign '" + displayTypeName(actual) +
            "' to '" + displayTypeName(expected) + "'",
            _fileName,
            getLine(line),
            line,
            col,
            len > 0 ? len : 1,
            "type mismatch"
        );
    }

    std::pair<int, int> locateAssignmentValue(int line, int valueIndex = 0) const {
        std::string source = getLine(line);

        if (source.empty()){
            return {0, 1};
        }

        std::size_t stop = source.size();
        int equalsCount = 0;
        int expressionStart = -1;
        int parenDepth = 0;
        int bracketDepth = 0;
        int braceDepth = 0;
        bool inString = false;
        bool escaped = false;

        for (int i = 0; i <= static_cast<int>(stop); ++i){
            char c = i < static_cast<int>(stop) ? source[i] : ';';

            if (inString){
                if (escaped){
                    escaped = false;
                } else if (c == '\\'){
                    escaped = true;
                } else if (c == '"'){
                    inString = false;
                }
                continue;
            }

            if (c == '"'){
                inString = true;
                continue;
            }

            if (c == '('){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    expressionStart = i;
                }
                ++parenDepth;
                continue;
            }

            if (c == ')'){
                if (parenDepth > 0){
                    --parenDepth;
                }
                continue;
            }

            if (c == '['){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    expressionStart = i;
                }
                ++bracketDepth;
                continue;
            }

            if (c == ']'){
                if (bracketDepth > 0){
                    --bracketDepth;
                }
                continue;
            }

            if (c == '{'){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    expressionStart = i;
                }
                ++braceDepth;
                continue;
            }

            if (c == '}'){
                if (braceDepth > 0){
                    --braceDepth;
                }
                continue;
            }

            bool topLevel =
                parenDepth == 0 &&
                bracketDepth == 0 &&
                braceDepth == 0;

            if (!topLevel){
                continue;
            }

            if (c == '='){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    int next = i + 1;

                    while (next < static_cast<int>(stop) &&
                           (source[next] == ' ' || source[next] == '\t')){
                        ++next;
                    }

                    expressionStart = next;
                }
                ++equalsCount;
                continue;
            }

            if (expressionStart < 0){
                continue;
            }

            if (c == ',' || c == ';'){
                int begin = expressionStart;
                int end = i;

                while (begin < end &&
                       (source[begin] == ' ' || source[begin] == '\t')){
                    ++begin;
                }

                while (end > begin &&
                       (source[end - 1] == ' ' || source[end - 1] == '\t')){
                    --end;
                }

                if (end > begin){
                    return {begin, end - begin};
                }

                return {begin > 0 ? begin : 0, 1};
            }
        }

        return {0, 1};
    }

    // ------------------------------------------------------------------
    // warn?*?*?+ tag ?
    // ------------------------------------------------------------------
    void warn(int line, const std::string& msg,
              int col = -1, int len = -1,
              const std::string& tag = "general")
    {
        if (!isWarning) return;                               // ??
        if (!tag.empty() && mutedWarnings.count(tag)) return;  // ??
        if (line <= 0) line = 1;
        _warnings.push_back(
            formatDiagnostic("warning", vox_clean_diagnostic_names(msg), line, col, len, tag, ""));
            _warnLocs.push_back({line, col});     // ?
    }

    // ------------------------------------------------------------------
    // reportTypeError?*?*?
    //   keepGoing == false ??
    //   keepGoing == true  ??_errors?
    //                        ?`return;` 
    // ------------------------------------------------------------------
    void reportTypeError(const std::string& msg, int line, int col, int len,
                         const std::string& hint)
    {
        if (line <= 0) line = 1;
        if (!keepGoing){
            throw CompileError(EX_TYPE, msg, _fileName, getLine(line),
                               line, col, len, hint);
        }
        _errors.push_back(
            formatDiagnostic("error", vox_clean_diagnostic_names(msg), line, col, len, "type", hint));
        _errLocs.push_back({line, col});      // ?
    }

private:
    std::vector<Token> _tokens;
    std::string _fileName, _text;
    std::string _baseDir;
    int _pos;
    Token _lastToken = Token(TokenType::END, "", 0);
    std::set<std::string> _knownNamespaces;
    std::set<std::string> _knownExceptions;
    std::set<std::string> _knownClasses;   // ?Class.method / obj.method
    std::set<std::string> _privateClasses; // ?import ?
    std::set<std::string> _privateFunctions; // ?
    std::set<std::string> _privateGlobals;   // ??
    std::set<std::string> _privateNamespaces;// ?namespace
    std::set<std::string> _structNames;    // ??structuct ?== ?
    std::map<std::string, std::set<std::string>> _classToNamespace; // ??{?namespace}?
    // Each class can define several one-argument `_new_` overloads, so a
    // class maps to all source types convertible through `_new_`.
    std::map<std::string, std::vector<std::string>> _classNewTargetType;
    std::map<std::string, std::set<std::string>> _classInstanceFields;
    std::set<std::string> _knownInterfaces;
    std::map<std::string, std::string> _knownEnumMembers;       // "Color.Red" ?"Color"
    std::set<std::string> _knownEnums;                          // ?
    std::set<std::string> _classesWithBoolOp;   // ?_bool_ ?
    std::map<std::string, std::set<std::string>> _interfaceMethods;
    std::map<std::string, std::set<std::string>> _abstractClassMethods;
    std::map<std::string, std::set<std::string>> _classConstFields;   // ?"Test" ?{"x"}
    std::map<std::string, std::set<std::string>> _classConstMethods;  // ?"Box" ?{"get"}
    // ????+ ?
    std::map<std::string, std::string> _declaredClasses;   // ??"class" / "canAppend"
    std::map<std::string, std::set<std::string>> _classMembers;
    std::map<std::string, std::string> _classCallReturns;
    using MagicIndexOverload = std::pair<std::vector<Param>, std::string>;
    std::map<std::string, std::vector<MagicIndexOverload>> _classIndexOverloads;
    std::map<std::string, std::set<std::string>> _classPrivateMethods;
    std::map<std::string, int> _canAppendClasses;
    std::map<std::string, std::vector<std::string>> _canAppendBases;
    std::map<std::string, std::map<std::string, std::vector<std::vector<Param>>>> _appendMethods;
    std::map<std::string, std::set<std::string>> _classPublicMembers;
    bool _inAppendContext = false;
    bool _inAsyncContext = false; // ??async ?

    std::string _currentAppendHostClass;
    struct AppendFriendInfo {
        bool allowAll = false;
        std::set<std::string> methodFriends;   // Append ?
        std::set<std::string> memberFriends;   // ??
        std::map<std::string, FriendPermission> perms; // explicit friend target -> read/write
        bool hasWildcardPerm = false;
        FriendPermission wildcardPerm;
    };
    std::map<std::string, AppendFriendInfo> _appendFriendInfo;

    std::string _currentAppendMethodName;   // ?typeCheck ?append ?
    // ??????`self.field = null` / `self.field = cond ? null : x` ?
    std::map<std::string, std::map<std::string, std::string>> _classFieldTypes;
    struct VarAccessBinding {
        std::shared_ptr<VarAccessSpec> spec;
        std::string ownerClass;
        bool isField = false;
        bool isStatic = false;
    };
    std::map<std::string, std::map<std::string, VarAccessBinding>> _classFieldAccessors;
    // ??vox_mod_Code_window??
    std::map<std::string, std::set<std::string>> _namespaceMembers;
    std::set<std::string> _modifyFunctions; // ??modify ?
    // ????vox_mod_Code_window" ?{"draw": "Draw"})
    std::map<std::string, std::map<std::string, std::string>> _namespaceVars;
    std::map<std::string, std::vector<std::vector<Param>>> _functionSignatures;
    std::map<std::string, std::string> _functionReturnTypes; // ???
    std::set<std::string> _genericFunctions;   // ??
    std::vector<std::map<std::string, std::string>> _typeScopeStack;
    std::vector<std::set<std::string>> _constScopeStack;   // ?const ?
    std::vector<std::map<std::string, VarAccessBinding>> _accessorScopeStack;
    std::shared_ptr<VarAccessSpec> _activeAccessorSpec;
    std::string _activeAccessorVar;
    bool _activeAccessorIsField = false;
    bool _allowOmittedSemicolonBeforeRBrace = false;
    std::set<std::string> _voxFunctionNames;   // Vox ?
    std::set<std::string> _externFunctions;    // ?extern ?
    std::set<std::string> _definedFunctionNames;                // ??body ?
    std::map<std::string, int> _declaredOnlyFunctionNames;      // ???line
    std::map<std::string, std::string> _namespaceAliases;  // "math" -> "vox_mod_math"
    std::map<std::string, std::set<std::string>> _ambiguousAliases;
    std::map<std::string, std::string> _parseVarTypes;     // ??
    std::shared_ptr<ProgramNode> _topLevelProgram;
    std::set<std::string> _importedModules;
    std::set<std::string> _importAllNs;        // ??Parser ?`.*` ?
    // ?from X using a, b; ???
    std::map<std::string, std::set<std::string>> _fromImportedNames;
    // ???indow ?Code.window from ?
    std::map<std::string, std::string> _aliasModulePaths;
    // `using OldType = NewName;` / `using Alias = ExistingType;`
    std::map<std::string, std::string> _typeAliases;
    std::set<std::string> _hiddenTypeNames;
    // ?om ?importNames?
    // raise 
    std::vector<std::size_t> _functionScopeBase;
    std::map<std::string, std::shared_ptr<NamespaceNode>> _importedNsNodes;
    // ????
    std::map<std::string, std::string> _relModuleNsByDir;
    std::set<std::string> _relModuleNsUsed;
    // ?gameNode / Lib.gameNode?
    //   ng namespace?"?
    std::map<std::string, std::string> _nsFile;   // ???
    std::map<std::string, std::string> _fileNs;   // ???
    std::map<std::string, std::string> _nsAlias;  // ???
    const std::set<std::string>& importedModules() const { return _importedModules; }
    std::vector<std::vector<std::string>> _scopeVarStack;
    // ??
    std::map<std::string, std::set<std::string>> _classSignals;                              // ???
    std::map<std::string, std::map<std::string, std::vector<Param>>> _classSignalParams;     // ?????
    std::set<std::string> _optionalLoopVars;   // ??foreach ?optional ?
    std::vector<std::string> _searchDirs;
    std::set<std::string> _templateParams;   // ?
    std::set<std::string> _globalVarNames;   // ??
    // ???????
    //   ?ui.v ?MOUSE_LEFT?typeCheck ?
    //   ?/ ?`.*` ?const?
    std::map<std::string, std::set<std::string>> _moduleVarOwners;
    std::string _moduleKey;   // ?inlineFile ?
    bool _nextDeclPrivate = false;   // ?namespace ?private
    int  _privateNsDepth = 0;        // ?private namespace ?
    std::vector<std::map<std::string, ConstraintSet>> _constraintStack;
    std::string _currentClassName;                          // ?
    bool _currentConstMethod = false;                       // ?const
    std::map<std::string, std::string> _classBaseMap;       // "Dog" ?"vox_mod_Code_xxx::Animal"
    // All direct non-interface base classes of a class (multiple inheritance).
    std::map<std::string, std::vector<std::string>> _classBaseLists;
    std::set<std::string> _classesWithWith;   // ?_with_ ?
    // ????
    std::map<std::string, std::vector<Param>> _signalSignatures;
    // ---- ?----
    std::vector<std::string> _warnings;             // ?
    std::vector<std::string> _errors;               // ?keepGoing ?

    std::vector<std::pair<int,int>> _warnLocs;   // ?line, col
    std::vector<std::pair<int,int>> _errLocs;    // ?

    std::map<std::string, int> _varDeclLine;        // ???
    std::set<std::string> _varUsed;                 // ?
    int _nsDepth = 0;                               // ?namespace ?
    int _semLoopDepth = 0;              // ?
    int _semSwitchDepth = 0;            // switch k ?
    std::string _currentFnReturnType;   // ??return ?
    std::string _semCurrentReturnType;  // ?
    std::size_t _collectedStmtCount = 0;
    bool _isTopLevel = false;   // ??Parser?using Code;
    bool _userImportedCode = false;   // ??using Code;

    // ??checkExprTypes ?_typeScopeStack?
    std::vector<std::map<std::string, std::string>> _chkScopes;

    void chkPush(){ _chkScopes.push_back({}); }
    void chkPop(){ if (!_chkScopes.empty()) _chkScopes.pop_back(); }

    void chkDeclare(const std::string& name, const std::string& ty){
        if (_chkScopes.empty()) return;
        if (name.empty() || ty.empty()) return;
        _chkScopes.back()[name] = ty;
    }

    std::string chkLookup(const std::string& name) const {
        for (auto it = _chkScopes.rbegin(); it != _chkScopes.rend(); ++it){
            auto f = it->find(name);
            if (f != it->end()) return f->second;
        }
        return "";
    }

    struct DeclInfo {
        std::string type;
        std::string name;
        int line;
        int col;
    };

    Token current() const { return _tokens[_pos]; }
    Token peek(std::size_t offset = 1) const {
        std::size_t idx = _pos + offset;
        if (idx >= _tokens.size()) return _tokens.back();
        return _tokens[idx];
    }
    Token advance(){
        Token token = current();
        if (token.type != TokenType::END){
            _lastToken = token;   // ??
            _pos++;
        }
        return token;
    }
    bool check(TokenType type) const { return current().type == type; }
    bool match(TokenType type){
        if (check(type)){ advance(); return true; }
        return false;
    }
    void eat(TokenType type){
        if (check(type)){ advance(); return; }
        if (type == TokenType::Semicolon && _allowOmittedSemicolonBeforeRBrace &&
            check(TokenType::RBrace)) {
            return;
        }
        
        std::string found = tokenTypeName(current().type);
        // ??identifier?
        if (current().type == TokenType::Identifier) {
            found += " '" + current().value + "'";
        }
        
        // ??
        raise(EX_SYNTAX, "Expected '" + tokenTypeName(type) +
              "', but encountered '" + found + "'",
              current().line, current().col, "expected '" + tokenTypeName(type) + "' here");
    }

    void eatGreater(){
        if (check(TokenType::Greater)){
            advance();
            return;
        }
        if (check(TokenType::Shr)){
            // ?>> ?>?Greater?Greater
            _tokens[_pos].type  = TokenType::Greater;
            _tokens[_pos].value = ">";
            Token gt(TokenType::Greater, ">", _tokens[_pos].line);
            _tokens.insert(_tokens.begin() + _pos + 1, gt);
            advance();      // ?>
            return;
        }
        raise(EX_SYNTAX,
            "Expected '>', but encountered '" + tokenTypeName(current().type) + "'",
            current().line);
    }

    static std::string trim(const std::string& s){
        std::string r = s;
        while (!r.empty() && (r.front() == ' ' || r.front() == '\t')) r.erase(r.begin());
        while (!r.empty() && (r.back()  == ' ' || r.back()  == '\t')) r.pop_back();
        return r;
    }

    // ?typeName ?
    static bool voxIsBuiltinTypeName(const std::string& n){
        static const std::set<std::string> k = {
            "int","int8","int16","int32","int64",
            "uint8","uint16","uint32","uint64",
            "float","double","bool","char","string","void","null"
        };
        std::string s = n;
        while (!s.empty() && (s.back() == '?' || s.back() == '&')) s.pop_back();  // ??
        return k.count(s) != 0;
    }

    // ???
    static const char* voxMagicOp(const std::string& op){
        if (op == "+")  return "_add_";
        if (op == "-")  return "_sub_";
        if (op == "*")  return "_mul_";
        if (op == "/")  return "_div_";
        if (op == "%")  return "_mod_";
        return nullptr;
    }

    // ?`is T` ?
    bool isKnownIsTargetName(const std::string& raw) const {
        std::string t = raw;

        // 1. 1A1?
        while (!t.empty() && t.back() == '?') t.pop_back();

        // 2. ?int[] ?int
        while (t.size() >= 2 && t.compare(t.size() - 2, 2, "[]") == 0){
            t.erase(t.size() - 2);
        }

        // 3. ?List<int> ?List
        auto cut = t.find_first_of("<[");
        if (cut != std::string::npos) t = t.substr(0, cut);

        // 4. ?vox_mod_Code_edit::Range ?Range
        std::string s = t;
        auto p = s.rfind("::");
        if (p != std::string::npos) s = s.substr(p + 2);

        // 5. ?/ ?tag?IsNode::toC ?tag ?
        static const std::set<std::string> kRuntimeTags = {
            "List", "FinalList", "Dict", "FinalDict",
            "Tuple", "tuple", "Set",
            "any", "bool", "char", "string", "void", "VoxObject",
            "int", "int8", "int16", "int32", "int64",
            "uint8", "uint16", "uint32", "uint64", "byte",
            "float", "double"
        };
        if (kRuntimeTags.count(t) || kRuntimeTags.count(s)) return true;

        // 6. ?
        if (_knownClasses.count(t)    || _knownClasses.count(s))    return true;
        if (_knownInterfaces.count(t) || _knownInterfaces.count(s)) return true;
        if (_knownEnums.count(t)      || _knownEnums.count(s))      return true;
        if (_knownExceptions.count(t) || _knownExceptions.count(s)) return true;

        // 7. ?variable is Dict ?T ?T ?is T?
        if (_templateParams.count(t) || _templateParams.count(s))   return true;

        return false;
    }

    // ??
    //   ?_classMembers??{? ?_classBaseMap 
    bool classHasMagic(const std::string& cls, const char* magic) const {
        if (cls.empty() || !magic) return false;

        auto probe = [&](const std::string& key) -> bool {
            if (key.empty()) return false;
            auto it = _classMembers.find(key);
            return it != _classMembers.end() && it->second.count(magic) > 0;
        };

        // 1) 11?vox_mod_xxx::DynamicInt?
        if (probe(cls)) return true;
        // 2) classMembers ?key?
        auto p = cls.rfind("::");
        std::string shortCls = (p != std::string::npos) ? cls.substr(p + 2) : cls;
        if (probe(shortCls)) return true;

        // 3) ?8 ?
        std::string cur = shortCls;
        for (int depth = 0; depth < 8; ++depth){
            auto bit = _classBaseMap.find(cur);
            if (bit == _classBaseMap.end()) break;
            std::string base = bit->second;
            auto q = base.rfind("::");
            if (q != std::string::npos) base = base.substr(q + 2);
            if (base.empty() || base == cur) break;
            if (probe(base)) return true;
            cur = base;
        }
        return false;
    }

    static std::string stripTypeDecorators(std::string typeName) {
        while (!typeName.empty() &&
               (typeName.back() == '?' || typeName.back() == '&')) {
            typeName.pop_back();
        }

        return typeName;
    }

    static std::string shortTypeName(const std::string& typeName) {
        std::string result = stripTypeDecorators(typeName);

        const std::size_t namespacePos = result.rfind("::");
        if (namespacePos != std::string::npos) {
            result = result.substr(namespacePos + 2);
        }

        return result;
    }

    static bool splitOuterGenericType(const std::string& typeName,
                                      std::string& base,
                                      std::string& inner) {
        const std::string normalized = stripTypeDecorators(typeName);
        const std::size_t lessPos = normalized.find('<');

        if (lessPos == std::string::npos ||
            normalized.empty() ||
            normalized.back() != '>') {
            return false;
        }

        base = normalized.substr(0, lessPos);
        inner = normalized.substr(
            lessPos + 1,
            normalized.size() - lessPos - 2
        );

        return true;
    }

    static std::vector<std::string> splitGenericArguments(
        const std::string& inner) {
        std::vector<std::string> result;
        int depth = 0;
        std::size_t start = 0;

        for (std::size_t i = 0; i < inner.size(); ++i) {
            const char c = inner[i];

            if (c == '<' || c == '(' || c == '[') {
                ++depth;
            } else if (c == '>' || c == ')' || c == ']') {
                --depth;
            } else if (c == ',' && depth == 0) {
                result.push_back(trim(inner.substr(start, i - start)));
                start = i + 1;
            }
        }

        if (start < inner.size()) {
            result.push_back(trim(inner.substr(start)));
        }

        return result;
    }

    bool isDerivedFrom(const std::string& derivedType,
                       const std::string& baseType) const {
        const std::string derived = shortTypeName(derivedType);
        const std::string expected = shortTypeName(baseType);

        if (derived.empty() || expected.empty() || derived == expected) {
            return false;
        }

        std::vector<std::string> pending{derived};
        std::set<std::string> seen{derived};
        while (!pending.empty()) {
            std::string current = pending.back();
            pending.pop_back();
            std::vector<std::string> bases;
            auto lit = _classBaseLists.find(current);
            if (lit != _classBaseLists.end()) {
                bases = lit->second;
            } else {
                auto baseIt = _classBaseMap.find(current);
                if (baseIt != _classBaseMap.end()) bases.push_back(baseIt->second);
            }
            for (const auto& rawBase : bases) {
                std::string nextBase = shortTypeName(rawBase);
                if (nextBase.empty() || nextBase == current) continue;
                if (nextBase == expected) return true;
                if (seen.insert(nextBase).second) pending.push_back(nextBase);
            }
        }
        return false;
    }

    bool isAssignableType(const std::string& actualType, const std::string& expectedType) const {
        const std::string actual = stripTypeDecorators(actualType);
        const std::string expected = stripTypeDecorators(expectedType);

        if (actual.empty() || expected.empty()) {
            return false;
        }

        if (actual == expected ||
            actual == "any" ||
            expected == "any") {
            return true;
        }

        std::string actualBase;
        std::string actualArgs;
        std::string expectedBase;
        std::string expectedArgs;

        const bool actualIsGeneric = splitOuterGenericType(actual, actualBase, actualArgs);

        const bool expectedIsGeneric = splitOuterGenericType(expected, expectedBase, expectedArgs);

        if (actualIsGeneric && expectedIsGeneric) {
            if (shortTypeName(actualBase) != shortTypeName(expectedBase)) {
                return false;
            }

            const std::vector<std::string> actualTypes =
                splitGenericArguments(actualArgs);

            const std::vector<std::string> expectedTypes =
                splitGenericArguments(expectedArgs);

            if (actualTypes.size() != expectedTypes.size()) {
                return false;
            }

            for (std::size_t i = 0; i < actualTypes.size(); ++i) {
                if (!isAssignableType(actualTypes[i], expectedTypes[i])) {
                    return false;
                }
            }

            return true;
        }

        if (actualIsGeneric != expectedIsGeneric) {
            return false;
        }

        return isDerivedFrom(actual, expected);
    }


    //  < 0 ?
    int inferCol(int line, const std::string& needle = "") const {
        std::string src = getLine(line);
        if (src.empty()) return 0;

        if (!needle.empty()){
            auto p = src.find(needle);
            if (p != std::string::npos) return (int)p;
        }
        // ?
        for (int i = 0; i < (int)src.size(); ++i){
            if (src[i] != ' ' && src[i] != '\t') return i;
        }
        return 0;
    }

    // ???token?token
    int posColFor(int line) const {
        if (_pos < _tokens.size() &&
            _tokens[_pos].line == line && _tokens[_pos].col >= 0){
            return _tokens[_pos].col;
        }
        if (_lastToken.line == line && _lastToken.col >= 0){
            return _lastToken.col;
        }
        return inferCol(line);
    }

    // ???
    int posLenFor(int line) const {
        if (_pos < _tokens.size() &&
            _tokens[_pos].line == line && !_tokens[_pos].value.empty()){
            return (int)_tokens[_pos].value.size();
        }
        if (_lastToken.line == line && !_lastToken.value.empty()){
            return (int)_lastToken.value.size();
        }
        return 1;
    }

    // 13Eerror / warning X111?
    // ?
    //   app.v:42:13: warning: implicit concat ... [type]
    //       string s = "n=" + ni;
    //                ^~~
    std::string formatDiagnostic(const std::string& kind,
                                 const std::string& msg,
                                 int line, int col, int len,
                                 const std::string& tag,
                                 const std::string& hint) const {
        std::string src = getLine(line);
        if (col < 0) col = inferCol(line);
        if (len <= 0) len = 1;

        std::ostringstream os;
        os << _fileName << ":" << line << ":" << (col + 1)
           << ": " << kind << ": " << msg;
        if (!tag.empty()) os << "  [" << tag << "]";
        os << "\n";

        if (!src.empty()){
            os << "    " << src << "\n    ";
            for (int i = 0; i < col && i < (int)src.size(); ++i){
                os << (src[i] == '\t' ? '\t' : ' ');
            }
            os << "^";
            for (int i = 1; i < len; ++i) os << "~";
        }
        if (!hint.empty()){
            os << "\n    (hint: " << hint << ")";
        }
        return os.str();
    }

    bool isTypeKeyword(TokenType type) const {
        return type == TokenType::KwInt    ||
               type == TokenType::KwString ||
               type == TokenType::KwBool   ||
               type == TokenType::KwChar   ||
               type == TokenType::KwVoid   ||
               type == TokenType::KwAny    ||
               type == TokenType::KwInt8   || type == TokenType::KwInt16  ||
               type == TokenType::KwInt32  || type == TokenType::KwInt64  ||
               type == TokenType::KwUInt8  || type == TokenType::KwUInt16 ||
               type == TokenType::KwUInt32 || type == TokenType::KwUInt64 ||
               type == TokenType::KwFloat  || type == TokenType::KwDouble ||
               type == TokenType::KwByte;
    }

        // ========================================================================
    //  ?/ ?/ ?
    //  ??typeCheckStmt
    // ========================================================================

    // -------------------- 1. ?--------------------
    //  ?` ?
    //    ?"?"    ??= ?????
    //    "X?"      ??X        ?ll ?+ ?
    // ------------------------------------------------------------------------
    enum class TyKind { Unknown, Str, Num, Chr, Bool, Obj };

    struct TyInfo {
        TyKind      kind     = TyKind::Unknown;
        bool        nullable = false;
        std::string base;      // ?? ?
        std::string full;      // ???

        std::string show() const {
            return (kind == TyKind::Unknown) ? std::string("?") : full;
        }
    };

    static TyInfo classifyTy(const std::string& t){
        TyInfo r;
        r.full = t;
        r.base = t;

        if (t.empty() || t == "?") {
            r.kind = TyKind::Unknown;
            return r;
        }

        // ?Reactive<int>?
        while (!r.base.empty() && r.base.back() == '?'){
            r.base.pop_back();
            r.nullable = true;
        }

        // Reactive<T> ?T ?
        // ?Reactive<T> ?T?
        while (r.base.rfind("Reactive<", 0) == 0 &&
            r.base.size() > 10 &&
            r.base.back() == '>'){
            r.base = r.base.substr(9, r.base.size() - 10);
        }

        const std::string& b = r.base;
        if (b == "string")                          r.kind = TyKind::Str;
        else if (b == "char")                       r.kind = TyKind::Chr;
        else if (b == "bool")                       r.kind = TyKind::Bool;
        else if (b == "any" || b == "void")         r.kind = TyKind::Unknown;
        else if (b == "int"   || b == "double" || b == "float"  || b == "byte" ||
                 b == "int8"  || b == "int16"  || b == "int32"  || b == "int64" ||
                 b == "uint8" || b == "uint16" || b == "uint32" || b == "uint64")
                                                    r.kind = TyKind::Num;
        else                                        r.kind = TyKind::Obj;
        return r;
    }

    static std::string opSymbol(TokenType t){
        switch (t){
            case TokenType::Plus:         return "+";
            case TokenType::Sub:          return "-";
            case TokenType::Mul:          return "*";
            case TokenType::Div:          return "/";
            case TokenType::Mod:          return "%";
            case TokenType::Less:         return "<";
            case TokenType::Greater:      return ">";
            case TokenType::LessEqual:    return "<=";
            case TokenType::GreaterEqual: return ">=";
            case TokenType::EqualEqual:   return "==";
            case TokenType::NotEqual:     return "!=";
            case TokenType::AmpAmp:       return "&&";
            case TokenType::PipePipe:     return "||";
            case TokenType::Amp:          return "&";
            case TokenType::Pipe:         return "|";
            case TokenType::Caret:        return "^";
            case TokenType::Shl:          return "<<";
            case TokenType::Shr:          return ">>";
            default:                      return "?";
        }
    }

    // ?
    // 1. ?
    // 2. ?
    // ?
    static const std::map<std::string, std::map<std::string, std::string>>&
    builtinMemberTypes() {
        static const std::map<std::string, std::map<std::string, std::string>> members = {
            {
                "string",
                {
                    {"size", "int"},
                    {"empty", "bool"},
                    {"substr", "string"},
                    {"find", "int"},
                    {"split", "List<string>"},
                    {"toUpper", "string"},
                    {"toLower", "string"},
                    {"trim", "string"},
                    {"trimStart", "string"},
                    {"trimEnd", "string"},
                    {"startsWith", "bool"},
                    {"endsWith", "bool"},
                    {"contains", "bool"},
                    {"indexOf", "int"},
                    {"lastIndexOf", "int"},
                    {"replace", "string"},
                    {"charCount", "int"},
                    {"charAt", "string"},
                    {"codeAt", "int"},
                    {"byteSize", "int"},
                    {"byteAt", "int"},
                    {"byteSubstr", "string"},
                    {"padLeft", "string"},
                    {"padRight", "string"},
                    {"repeat", "string"},
                    {"reverse", "string"},
                    {"format", "string"},
                    {"slice", "string"},
                    {"insert", "string"},
                    {"erase", "string"},
                    {"toInt", "int"},
                    {"toInt64", "int64"},
                    {"toDouble", "double"},
                }
            },
            {
                "List",
                {
                    {"add", ""},
                    {"remove", ""},
                    {"insert", ""},
                    {"clear", ""},
                    {"indexOf", "int"},
                    {"contains", "bool"},
                    {"slice", "List<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"join", "string"},
                    {"extend", ""},
                    {"any", "bool"},
                    {"all", "bool"},
                    {"each", ""},
                    {"map", "List<any>"},
                    {"swap", ""},
                    {"pop", ""},
                    {"toString", "string"}
                }
            },
            {
                "FinalList",
                {
                    {"indexOf", "int"},
                    {"contains", "bool"},
                    {"slice", "FinalList<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"join", "string"},
                    {"add", ""},
                    {"extend", ""},
                    {"any", "bool"},
                    {"all", "bool"},
                    {"each", ""},
                    {"map", "List<any>"},
                    {"swap", ""},
                    {"pop", ""},
                    {"toString", "string"}
                }
            },
            {
                "Dict",
                {
                    {"add", ""},
                    {"remove", ""},
                    {"clear", ""},
                    {"indexOf", "int"},
                    {"contains", "bool"},
                    {"get", "any"},
                    {"keys", "List<any>"},
                    {"values", "List<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"toString", "string"}
                }
            },
            {
                "FinalDict",
                {
                    {"add", ""},
                    {"contains", "bool"},
                    {"get", "any"},
                    {"keys", "List<any>"},
                    {"values", "List<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"toString", "string"}
                }
            },
            {
                "any",
                {
                    {"read", "any"},
                    {"write", "bool"},
                    {"call", "any"},
                    {"destroy", "bool"}
                }
            }
        };

        return members;
    }

    // ============================================================
    // ??List ?
    //   ?Vox  C++ 0411?Pipe ?List<Pipe>
    //   ?remove?Vox ?TypeException?
    // ============================================================
    static std::string stripContainerDecorators(std::string t){
        while (!t.empty() && (t.back() == '?' || t.back() == '&')) t.pop_back();
        if (t.rfind("weak ", 0) == 0) t = t.substr(5);
        return t;
    }

    //  ?
    bool isLibrarySourceFile() const {
        std::string p = _fileName;
        std::transform(p.begin(), p.end(), p.begin(),
                       [](unsigned char c){ return (char)std::tolower(c); });
        std::replace(p.begin(), p.end(), '\\', '/');
        return p.find("/lib/") != std::string::npos;
    }

    static std::string containerElementTypeOf(const std::string& typeName){
        std::string s = stripContainerDecorators(typeName);
        if (s.size() >= 2 && s.compare(s.size() - 2, 2, "[]") == 0){
            return s.substr(0, s.size() - 2);
        }
        if (s.rfind("List<", 0) == 0 && !s.empty() && s.back() == '>'){
            return s.substr(5, s.size() - 6);
        }
        if (s.rfind("FinalList<", 0) == 0 && !s.empty() && s.back() == '>'){
            return s.substr(10, s.size() - 11);
        }
        return "";
    }

    bool isEqualityComparableType(const std::string& typeName){
        std::string t = stripContainerDecorators(typeName);
        if (t.empty() || t == "?" || t == "any" || t == "void") return false;

        // ?/ tuple?==?
        if (t.size() >= 2 && t.compare(t.size() - 2, 2, "[]") == 0) return true;
        if (t.rfind("List<", 0) == 0 || t.rfind("FinalList<", 0) == 0 ||
            t.rfind("Dict<", 0) == 0 || t.rfind("FinalDict<", 0) == 0 ||
            t.rfind("tuple<", 0) == 0) return true;

        if (t.rfind("std::", 0) == 0) return false;
        if (t.find('(') != std::string::npos) return false;   // ?

        if (t == "int"  || t == "int8"  || t == "int16" || t == "int32" || t == "int64" ||
            t == "uint8"|| t == "uint16"|| t == "uint32"|| t == "uint64" ||
            t == "byte" || t == "float" || t == "double"|| t == "bool" ||
            t == "char" || t == "string"){
            return true;
        }

        const std::string base = lastTypeSegment(t);
        if (_knownEnums.count(base)) return true;
        if (_structNames.count(base)) return true;   // struct ?==
        if (_knownInterfaces.count(base)) return true;             // ??shared_ptr?
        if (vox_abstract_classes().count(base)) return true;        // ??shared_ptr
        if (vox_has_subclasses().count(base)) return true;          // ??shared_ptr
        if (_classMembers.count(base) && _classMembers[base].count("_eq_")) return true;
        return false;
    }

    // ============================================================
    // ?`_del_`  / move-only?List ?
    //   `_del_` ??vox::List<T> ?add/remove/
    //   ?copy ??C++ ?operator= ?
    // ============================================================
    bool classIsMoveOnly(const std::string& typeName) const {
        std::string t = typeName;
        while (!t.empty() && (t.back() == '?' || t.back() == '&')) t.pop_back();
        if (t.rfind("weak ", 0) == 0) t = t.substr(5);
        if (t.empty() || t == "?" || t == "any") return false;

        // ?`_del_`  shared_ptr?
        //   1?move-only?
        if (vox_is_shared_owned(t)) return false;

        const std::string base = lastTypeSegment(t);
        auto it = _classMembers.find(base);
        if (it == _classMembers.end()) return false;
        return it->second.count("_del_") > 0;
    }

    // ?List<T> / T[] / FinalList<T> ?T?move-only?T?
    // ?""?
    std::string moveOnlyContainerElement(const std::string& typeName) const {
        std::string s = typeName;
        while (!s.empty() && (s.back() == '?' || s.back() == '&')) s.pop_back();
        if (s.rfind("weak ", 0) == 0) s = s.substr(5);

        std::string elem;
        if (s.size() >= 2 && s.compare(s.size() - 2, 2, "[]") == 0){
            elem = s.substr(0, s.size() - 2);
        } else if (s.rfind("List<", 0) == 0 && !s.empty() && s.back() == '>'){
            elem = s.substr(5, s.size() - 6);
        } else if (s.rfind("FinalList<", 0) == 0 && !s.empty() && s.back() == '>'){
            elem = s.substr(10, s.size() - 11);
        } else {
            return "";
        }

        if (auto nested = moveOnlyContainerElement(elem); !nested.empty()) return nested;
        return classIsMoveOnly(elem) ? elem : "";
    }

    void reportMoveOnlyInContainer(const std::string& what,
                                   const std::string& typeName,
                                   const std::string& elem,
                                   int line,
                                   const std::string& hint){
        const std::string elemName = displayTypeName(elem);
        const std::string lineStr = getLine(line);
        int col = hint.empty() ? -1 : (int)lineStr.find(hint);
        if (col < 0) col = 0;
        const int len = hint.empty() ? 1 : (int)hint.size();

        throw CompileError(EX_TYPE,
            what + " has type '" + typeName + "', but class '" + elemName +
            "' defines '_del_' and is move-only (copy constructor is deleted).\n"
            "  Containers such as 'List<" + elemName + ">' need copyable elements, "
            "so this cannot compile.\n"
            "  Remove '_del_' and release resources explicitly "
            "(e.g. increment 'score' inside PipeManager.remove).",
            _fileName, lineStr, line, col, len,
            "move-only class in container");
    }

    // ??variadic ?
    void checkMoveOnlySignature(const std::vector<Param>& params,
                                const std::string& returnType,
                                int fallbackLine,
                                const std::string& context){
        if (auto elem = moveOnlyContainerElement(returnType); !elem.empty()){
            reportMoveOnlyInContainer(context + " return type", returnType, elem,
                                      fallbackLine, context);
        }
        for (const auto& p : params){
            if (!p.isVariadic) continue;
            if (!classIsMoveOnly(p.type)) continue;

            const int ln = p.line > 0 ? p.line : fallbackLine;
            throwAtLine(EX_TYPE,
                "'" + context + "' has variadic parameter '*" + p.type + " " + p.name +
                "', which is lowered to 'List<" + displayTypeName(p.type) + ">'.\n"
                "  Class '" + displayTypeName(p.type) +
                "' defines '_del_' and is move-only, so it cannot be stored in a "
                "List/array.\n"
                "  Remove '_del_' and release resources explicitly.",
                ln);
        }
    }

    // ?const ?
    //   Vox ?const ?const?C++ ?const ?
    //   ?add/remove/clear ?Vox ?
    //   ?C++ ?const ?
    bool isConstObjectExpr(const AstNodePtr& n){
        if (!n) return false;
        if (std::dynamic_pointer_cast<SelfNode>(n)){
            return _currentConstMethod;
        }
        if (auto v = std::dynamic_pointer_cast<VariableNode>(n)){
            return isConstVar(v->name);
        }
        if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(n)){
            std::string objType;
            if (auto ov = std::dynamic_pointer_cast<VariableNode>(ma->object)){
                objType = lookupVarType(ov->name);
            } else if (std::dynamic_pointer_cast<SelfNode>(ma->object)){
                objType = _currentClassName;
            }
            if (!objType.empty() && objType != "?"){
                std::string cls = lastTypeSegment(objType);
                auto it = _classConstFields.find(cls);
                if (it != _classConstFields.end() && it->second.count(ma->member)){
                    return true;
                }
            }
            return isConstObjectExpr(ma->object);
        }
        return false;
    }

    void checkConstMethodCall(CallNode& call){
        auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee);
        if (!m) return;

        if (!isConstObjectExpr(m->object)) return;

        static const std::set<std::string> mutators = {
            "add", "remove", "clear", "insert", "append", "push",
            "pop", "erase", "sort", "reverse", "resize", "fill"
        };

        std::string objType = inferExprType(m->object);
        if (objType.empty() || objType == "?") objType = inferTypeExpr(m->object);

        std::string base = objType;
        while (!base.empty() && (base.back() == '?' || base.back() == '&')) base.pop_back();
        auto lt = base.find('<');
        if (lt != std::string::npos) base = base.substr(0, lt);
        auto ns = base.rfind("::");
        if (ns != std::string::npos) base = base.substr(ns + 2);

        std::string lineStr = getLine(call.line);
        int col = (int)lineStr.find(m->member);
        if (col < 0) col = m->col;

        // ize / indexOf / get ?
        if (base == "List" || base == "Dict" ||
            base == "FinalList" || base == "FinalDict"){
            if (mutators.count(m->member)){
                throw CompileError(EX_VALUE,
                    "cannot call mutating method '" + m->member + "' on a const value",
                    _fileName, lineStr, call.line, col, (int)m->member.size(),
                    "const value");
            }
            return;
        }

        // onst ?const ?
        if (_knownClasses.count(base) || _knownInterfaces.count(base)){
            auto it = _classConstMethods.find(base);
            if (it == _classConstMethods.end() || !it->second.count(m->member)){
                throw CompileError(EX_VALUE,
                    "cannot call non-const method '" + m->member + "' on a const " + base +
                    " -mark the method as 'const' if it does not modify self",
                    _fileName, lineStr, call.line, col, (int)m->member.size(),
                    "const method");
            }
            return;
        }

        // /?
        if (mutators.count(m->member)){
            throw CompileError(EX_VALUE,
                "cannot call mutating method '" + m->member + "' on a const value",
                _fileName, lineStr, call.line, col, (int)m->member.size(),
                "const value");
        }
    }

    void checkContainerMethodCall(CallNode& call, MemberAccessNode& m){
        const std::string& fn = m.member;
        if (fn != "remove" && fn != "indexOf" && fn != "contains") return;

        // ??
        //   ?ScreenGroup.remove?C++ ?
        if (isLibrarySourceFile()) return;

        if (call.args.size() != 1) return;
        if (std::dynamic_pointer_cast<NamedArgNode>(call.args[0])) return;

        std::string objT = inferExprType(m.object);
        if (objT.empty() || objT == "?") objT = inferTypeExpr(m.object);
        std::string elem = containerElementTypeOf(objT);
        if (elem.empty() || elem == "?" || elem == "any") return;

        std::string argT = inferExprType(call.args[0]);
        if (argT.empty() || argT == "?") argT = inferTypeExpr(call.args[0]);
        if (argT.empty() || argT == "?") return;

        const std::string listName = "List<" + displayTypeName(elem) + ">";
        const bool indexForm = (fn == "remove") && isAssignable(argT, "int");

        std::string lineStr = getLine(call.line);
        int col = (int)lineStr.find(fn);
        if (col < 0) col = 0;

        if (!indexForm && !isAssignable(argT, elem)){
            std::string hint;
            if (argT == objT || containerElementTypeOf(argT) == elem){
                hint = "\n  (hint: you passed the whole list -remove one element instead, "
                       "e.g. '.remove(pipe)' inside the foreach)";
            }
            throw CompileError(EX_TYPE,
                "argument 1 of '" + listName + "." + fn + "' must be 'int' or '"
                + displayTypeName(elem) + "', not '" + displayTypeName(argT) + "'" + hint,
                _fileName, lineStr, call.line, col, (int)fn.size(),
                "wrong argument type");
        }

        if (!indexForm && !isEqualityComparableType(elem)){
            const std::string shortElem = displayTypeName(elem);
            throw CompileError(EX_TYPE,
                "value-based '" + fn + "' on '" + listName + "' requires equality, but class '"
                + shortElem + "' has no '_eq_'.\n"
                "  Either add: public bool _eq_(" + shortElem + " o) const { ... }\n"
                "  or remove by index: list.remove(index).",
                _fileName, lineStr, call.line, col, (int)fn.size(),
                "no equality");
        }
    }

    // -------------------- 2. ?--------------------
    //  ??"?"? ?
    //  ?NewNode / CastNode ?AstNodes.h ?
    // ------------------------------------------------------------
    std::string inferTypeExpr(const AstNodePtr& n){
        if (!n) return "?";

        if (std::dynamic_pointer_cast<NumberNode>(n)) return "int";
        if (std::dynamic_pointer_cast<FloatNode>(n))  return "double";
        if (std::dynamic_pointer_cast<BoolNode>(n))   return "bool";
        if (std::dynamic_pointer_cast<CharNode>(n))   return "char";
        if (std::dynamic_pointer_cast<StringNode>(n)) return "string";
        if (std::dynamic_pointer_cast<TypeofNode>(n)) return "string";
        if (std::dynamic_pointer_cast<HasAttrNode>(n)) return "bool";
        if (std::dynamic_pointer_cast<IsNode>(n))     return "bool";
        if (std::dynamic_pointer_cast<IsNullNode>(n)) return "bool";
        if (std::dynamic_pointer_cast<NullNode>(n))   return "?";

        if (auto v = std::dynamic_pointer_cast<VariableNode>(n)){
            // ????_parseVarTypes
            if (!_chkScopes.empty()){
                std::string t = chkLookup(v->name);
                if (t.empty() || t == "?") {
                    // ?check scope ?
                    auto it = _parseVarTypes.find(v->name);
                    if (it != _parseVarTypes.end()) t = it->second;
                }
                return t.empty() ? "?" : t;      // ?= ?= ?
            }
            // X111?
            std::string t = lookupVarType(v->name);
            if (t.empty() || t == "?"){
                auto it = _parseVarTypes.find(v->name);
                if (it != _parseVarTypes.end()) t = it->second;
            }
            return t.empty() ? "?" : t;
        }

        if (std::dynamic_pointer_cast<SelfNode>(n)){
            return _currentClassName.empty() ? "?" : _currentClassName;
        }

        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n)) {
            if (!m->object || m->namespaceAccess) {
                return "?";
            }

            std::string objectType;

            if (std::dynamic_pointer_cast<SelfNode>(m->object)) {
                objectType = _currentClassName;
            } else {
                objectType = inferTypeExpr(m->object);
            }

            if (objectType.empty() || objectType == "?") {
                return "?";
            }

            while (!objectType.empty() &&
                   (objectType.back() == '?' ||
                    objectType.back() == '&')) {
                objectType.pop_back();
            }

            if (objectType.rfind("weak ", 0) == 0) {
                objectType = objectType.substr(5);
            }

            const std::size_t genericPos = objectType.find('<');
            if (genericPos != std::string::npos) {
                objectType = objectType.substr(0, genericPos);
            }

            if ((objectType == "any" || objectType == "VoxObject") && m->member == "value") return "any";
            const std::string className = lastTypeSegment(objectType);
            const auto classIt = _classFieldTypes.find(className);

            if (classIt == _classFieldTypes.end()) {
                return "?";
            }

            const auto fieldIt = classIt->second.find(m->member);

            if (fieldIt == classIt->second.end()) {
                return "?";
            }

            return fieldIt->second;
        }

        if (auto call = std::dynamic_pointer_cast<CallNode>(n)){
            std::string name = callCalleeName(call->callee);

            // Built-in Code.range()/rangeReverse() return FinalList<int>.
            // Knowing their return type lets operator checking report a Vox
            // diagnostic for e.g. `range(n) - 1` instead of leaking a g++ error.
            if (name == "range" || name == "rangeReverse") return "FinalList<int>";

            if (!name.empty()){
                auto it = _functionReturnTypes.find(name);
                if (it != _functionReturnTypes.end()){
                    return it->second;
                }
            }

            // ?builtinMemberTypes() ?
            // ?Vox ?int64?int64_t?
            if (auto member = std::dynamic_pointer_cast<MemberAccessNode>(call->callee)) {
                const std::string objectType = inferTypeExpr(member->object);

                const std::string baseType = memberBaseType(objectType);

                if ((baseType == "List" || baseType == "FinalList") &&
                    member->member == "pop") {
                    std::string elem = containerElementTypeOf(objectType);
                    if (!elem.empty()) return elem;
                }
                const auto& allMembers = builtinMemberTypes();

                auto typeIt = allMembers.find(baseType);

                if (typeIt != allMembers.end()) {
                    auto memberIt = typeIt->second.find(member->member);

                    if (memberIt != typeIt->second.end() &&
                        !memberIt->second.empty()) {
                        return memberIt->second;
                    }
                }
            }

            return "?";
        }

        if (auto nn   = std::dynamic_pointer_cast<NewNode>(n))  return nn->className;     // ??
        if (auto uw = std::dynamic_pointer_cast<UnwrapNode>(n)) return inferTypeExpr(uw->expr);
        if (auto cast = std::dynamic_pointer_cast<CastNode>(n)) return cast->targetType;  // ??

        if (auto coalesce = std::dynamic_pointer_cast<NullCoalesceNode>(n)) {
            if (!coalesce->left || !coalesce->right) return "?";

            std::string leftType = inferTypeExpr(coalesce->left);
            std::string rightType = inferTypeExpr(coalesce->right);

            if (!rightType.empty() && rightType != "?") {
                if (rightType.back() == '?') rightType.pop_back();
                return rightType;
            }

            if (!leftType.empty() && leftType != "?") {
                if (leftType.back() == '?') leftType.pop_back();
                return leftType;
            }

            return "?";
        }

        if (auto bin = std::dynamic_pointer_cast<BinaryNode>(n)){
            const TokenType op = bin->op;

            TyInfo l = classifyTy(inferTypeExpr(bin->left));
            TyInfo r = classifyTy(inferTypeExpr(bin->right));
            if (op == TokenType::Plus){
                if (l.kind == TyKind::Str || r.kind == TyKind::Str) return "string";
                if ((l.kind == TyKind::Num || l.kind == TyKind::Chr) &&
                    (r.kind == TyKind::Num || r.kind == TyKind::Chr)) return "int";
                return "?";
            }
            if (op == TokenType::Less      || op == TokenType::Greater      ||
                op == TokenType::LessEqual || op == TokenType::GreaterEqual ||
                op == TokenType::EqualEqual|| op == TokenType::NotEqual     ||
                op == TokenType::AmpAmp    || op == TokenType::PipePipe)  return "bool";
            if (op == TokenType::Sub  || op == TokenType::Mul || op == TokenType::Div ||
                op == TokenType::Mod){
                // ?namicInt * DynamicInt ?DynamicInt
                if (l.kind == TyKind::Obj || r.kind == TyKind::Obj){
                    if (l.kind == TyKind::Obj && l.base != "?" ) return l.full;
                    if (r.kind == TyKind::Obj && r.base != "?" ) return r.full;
                }
                return "int";
            }
            if (op == TokenType::Amp || op == TokenType::Pipe || op == TokenType::Caret ||
                op == TokenType::Shl || op == TokenType::Shr) return "int";
            return "?";
        }
        return "?";
    }

    // ?
    // ilt -> split ?
    static int editDistance(const std::string& a,
                            const std::string& b)
    {
        const std::size_t rows = a.size() + 1;
        const std::size_t cols = b.size() + 1;

        std::vector<std::vector<int>> dp(
            rows, std::vector<int>(cols, 0));

        for (std::size_t i = 0; i < rows; ++i) {
            dp[i][0] = static_cast<int>(i);
        }

        for (std::size_t j = 0; j < cols; ++j) {
            dp[0][j] = static_cast<int>(j);
        }

        for (std::size_t i = 1; i < rows; ++i) {
            for (std::size_t j = 1; j < cols; ++j) {
                const int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;

                dp[i][j] = std::min({
                    dp[i - 1][j] + 1,        // ?
                    dp[i][j - 1] + 1,        // ?
                    dp[i - 1][j - 1] + cost  // ?
                });
            }
        }

        return dp[a.size()][b.size()];
    }

    // 11}1117?
    // string?      -> string
    // List<string> -> List
    // Dict<string, int> -> Dict
    static std::string memberBaseType(std::string typeName) {
        while (!typeName.empty() &&
            (typeName.back() == '?' || typeName.back() == '&')) {
            typeName.pop_back();
        }

        // ??T[] ?C++ ?vox::List<T>?
        //   ?Pipe[].indexOf(...) E1?int ?"?"
        if (typeName.size() >= 2 &&
            typeName.compare(typeName.size() - 2, 2, "[]") == 0) {
            return "List";
        }

        const std::size_t genericPos = typeName.find('<');
        if (genericPos != std::string::npos) {
            typeName = typeName.substr(0, genericPos);
        }

        const std::size_t namespacePos = typeName.rfind("::");
        if (namespacePos != std::string::npos) {
            typeName = typeName.substr(namespacePos + 2);
        }

        // ?Vox 1?
        // String ?C++ ring ?Vox ?
        if (typeName == "String") {
            return "string";
        }

        return typeName;
    }

    void checkBuiltinMemberAccess(const std::shared_ptr<MemberAccessNode>& member) {
        if (!member || !member->object) {
            return;
        }

        const std::string objectType = inferTypeExpr(member->object);

        // any?
        if (objectType.empty() ||
            objectType == "?" ||
            objectType == "any") {
            return;
        }

        const std::string baseType = memberBaseType(objectType);

        const auto& allMembers = builtinMemberTypes();

        auto typeIt = allMembers.find(baseType);

        // ?
        if (typeIt == allMembers.end()) {
            return;
        }

        const auto& members = typeIt->second;
        if (members.count(member->member) > 0) {
            return;
        }

        std::string suggestion;
        int bestDistance = 3;

        for (const auto& entry : members) {
            const std::string& candidate = entry.first;
            const int distance = editDistance(member->member, candidate);

            if (distance < bestDistance) {
                bestDistance = distance;
                suggestion = candidate;
            }
        }

        std::string message = "type '" + baseType + "' has no member '" + member->member + "'";

        std::string hint;

        if (!suggestion.empty()) {
            hint = "did you mean '" + suggestion + "'?";
        } else {
            hint = "check the member name";
        }

        const int line = member->line > 0 ? member->line : 1;
        const int col  = member->col >= 0 ? member->col : 0;
        const int len  = member->member.empty() ? 1 : static_cast<int>(member->member.size());

        reportTypeError(message, line, col, len, hint);
    }

    void checkPrivateMethodAccess(const AstNodePtr& node){
        auto call = std::dynamic_pointer_cast<CallNode>(node);
        if (!call) return;

        auto member = std::dynamic_pointer_cast<MemberAccessNode>(call->callee);
        if (!member || !member->object || member->namespaceAccess) return;

        std::string objectType = inferTypeExpr(member->object);
        if (objectType.empty() || objectType == "?" || objectType == "any") return;

        while (!objectType.empty() &&
               (objectType.back() == '?' || objectType.back() == '&')){
            objectType.pop_back();
        }

        const std::size_t genericPos = objectType.find('<');
        if (genericPos != std::string::npos){
            objectType = objectType.substr(0, genericPos);
        }

        const std::size_t namespacePos = objectType.rfind("::");
        const std::string className = namespacePos == std::string::npos ? objectType : objectType.substr(namespacePos + 2);

        auto it = _classPrivateMethods.find(className);
        if (it == _classPrivateMethods.end() ||
            it->second.count(member->member) == 0){
            return;
        }

        const bool calledFromSameClass = !_currentClassName.empty() &&
                                         _currentClassName == className;
        if (calledFromSameClass) return;

        const int line = member->line > 0 ? member->line : call->line;
        const int col = member->col >= 0 ? member->col : inferCol(line, member->member);
        const int len = static_cast<int>(member->member.size());

        throwAtPos(EX_TYPE,
                   "method '" + className + "." + member->member +
                   "()' is private and cannot be accessed here",
                   line,
                   col,
                   len);
    }

    static bool isStringifiableContainer(const std::string& rawType){
        std::string base = rawType;

        while (!base.empty() &&
            (base.back() == '?' || base.back() == '&')) {
            base.pop_back();
        }

        auto lt = base.find('<');
        if (lt != std::string::npos) {
            base = base.substr(0, lt);
        }

        auto ns = base.rfind("::");
        if (ns != std::string::npos) {
            base = base.substr(ns + 2);
        }

        return base == "List" ||
            base == "FinalList" ||
            base == "Dict" ||
            base == "FinalDict";
    }

    // -------------------- 3. ?--------------------
    //  ?BinaryNode ?token ?line/col
    //  ??+ - * ?Debug.log ?
    // --------------------------------------------------------------------------
    void checkBinaryTypes(const std::shared_ptr<BinaryNode>& bin){
        if (!bin) return;

        const TokenType op = bin->op;
        const std::string rawL = inferTypeExpr(bin->left);
        const std::string rawR = inferTypeExpr(bin->right);
        TyInfo L = classifyTy(rawL);
        TyInfo R = classifyTy(rawR);

        const int line = (bin->line > 0) ? bin->line : 1;
        const int col  = bin->col;
        const int len  = (int)opSymbol(op).size();

        auto err = [&](const std::string& msg, const std::string& hint){
            reportTypeError(msg, line, col, len, hint);
        };
        auto wrn = [&](const std::string& msg, const std::string& tag){
            warn(line, msg, col, len, tag);
        };
        // soft ?soft???
        auto soft = [&](const std::string& msg, const std::string& hint){
            if (strictBinaryOps){
                reportTypeError(msg, line, col, len, hint);
            } else {
                wrn(msg + "   (strictBinaryOps=false, only a warning)", "type");
            }
        };
        
        // ???
        if (L.kind == TyKind::Unknown || R.kind == TyKind::Unknown) return;

        const bool hasStr = (L.kind == TyKind::Str || R.kind == TyKind::Str);

        // ============ ? - * / % ============
        const bool isArith = (op == TokenType::Plus || op == TokenType::Sub ||
                              op == TokenType::Mul  || op == TokenType::Div ||
                              op == TokenType::Mod);
        if (isArith){
            // '+' ?string ??
            if (op == TokenType::Plus && hasStr){
                auto checkSide = [&](const TyInfo& T, const char* which){
                    // ??string?
                    if (T.kind == TyKind::Str){
                        if (T.nullable){
                            wrn(std::string("implicit concat: ") + which
                                + " operand is nullable '" + T.full
                                + "' -- a null value becomes \"\" (empty string) (o_O)",
                                "type");
                        }
                        return;
                    }
                    if (T.kind == TyKind::Chr){
                        return;
                    }

                    // List / FinalList / Dict / FinalDict ?vox_str()
                    // ?
                    if (T.kind == TyKind::Obj &&
                        isStringifiableContainer(T.base)) {
                        return;
                    }
                    // ??string t? / Foo?ull -> "" ?+ ?
                    if (T.nullable){
                        wrn(std::string("implicit concat: ") + which
                            + " operand has nullable type '" + T.full
                            + "' -- a null value becomes \"\" (empty string) (o_O)",
                            "type");
                        return;
                    }

                    // ??_string_?
                    //   `"" + rect` / `"x=" + obj` ?codegen ?obj._string_()
                    //   ?Vox 11}111?
                    if (classHasMagic(T.base, "_string_")) return;

                    err("cannot add '" + L.show() + "' and '" + R.show()
                        + "' directly. Use '(string)' to cast the "
                        + which + " operand to string first.\n"
                        + "  e.g.  "
                        + ((std::string(which) == "left")
                           ? ("(string)" + L.base + " + " + R.base)
                           : (L.base + " + (string)" + R.base)),
                        "need explicit (string) cast");
                };
                checkSide(L, "left");
                checkSide(R, "right");
                return;
            }

            // '-' '*' '/' '%' ?string
            if (hasStr){
                err(std::string("operator '") + opSymbol(op)
                    + "' cannot be applied to a string operand ('"
                    + L.show() + "' " + opSymbol(op) + " '" + R.show() + "')  (-_-)",
                    "string only supports '+' for concatenation");
                return;
            }

            // Point<T> pointer arithmetic: p + n, n + p, p - n, p1 - p2.
            if (isPointTypeName(rawL) || isPointTypeName(rawR)) {
                if (isPointTypeName(rawL)) {
                    if ((op == TokenType::Plus || op == TokenType::Sub) && isIntegerType(rawR)) return;
                    if (op == TokenType::Sub && isPointTypeName(rawR)) return;
                }
                if (isPointTypeName(rawR) && op == TokenType::Plus && isIntegerType(rawL)) return;
                err("operator '" + opSymbol(op) + "' cannot be applied to Point operands ("
                    + L.show() + " " + opSymbol(op) + " " + R.show()
                    + "); Point supports + / - with an integer, Point - Point, and comparisons",
                    "pointer arithmetic");
                return;
            }

            // char X111?7' - '0'?
            const bool numL = (L.kind == TyKind::Num || L.kind == TyKind::Chr);
            const bool numR = (R.kind == TyKind::Num || R.kind == TyKind::Chr);
            if (!numL || !numR){
                // ?namicInt ?_mul_ / _add_ / _sub_ ...
                //   codegen ?rem._mul_(other)?E??
                if (const char* magic = voxMagicOp(opSymbol(op))){
                    if (classHasMagic(L.base, magic) || classHasMagic(R.base, magic)){
                        // ional<T> ?
                        if (L.nullable || R.nullable){
                            err(std::string("cannot apply '") + opSymbol(op)
                                + "' to nullable type ('" + L.show() + "' "
                                + opSymbol(op) + " '" + R.show() + "')\n"
                                + "  (C++ side is std::optional<T>, it must be unwrapped first)",
                                "unwrap with '?? 0' or an 'if (x is not null)' guard");
                        }
                        return;
                    }
                }
                err(std::string("operator '") + opSymbol(op)
                    + "' expects numeric operands, got '" + L.show()
                    + "' and '" + R.show() + "'  (o_O)",
                    "cast to a number first");
                return;
            }
            if (L.nullable || R.nullable){
                // ll ?0 ?
                if (L.nullable && !std::dynamic_pointer_cast<UnwrapNode>(bin->left)) {
                    bin->left = std::make_shared<UnwrapNode>(bin->left, line, col, len);
                }
                if (R.nullable && !std::dynamic_pointer_cast<UnwrapNode>(bin->right)) {
                    bin->right = std::make_shared<UnwrapNode>(bin->right, line, col, len);
                }
                wrn("nullable value used in arithmetic: null is treated as 0", "type");
            }
            return;
        }

        // ============ ? > <= >= == != ============
        const bool isCmp = (op == TokenType::Less      || op == TokenType::Greater ||
                            op == TokenType::LessEqual || op == TokenType::GreaterEqual ||
                            op == TokenType::EqualEqual|| op == TokenType::NotEqual);
        if (isCmp){
            if (hasStr){
                const bool stringCharPair =
                    (L.kind == TyKind::Str && R.kind == TyKind::Chr) ||
                    (L.kind == TyKind::Chr && R.kind == TyKind::Str);

                // string ?char ?
                // char ?1 ?string ?
                const bool equality =
                    op == TokenType::EqualEqual ||
                    op == TokenType::NotEqual;

                if (stringCharPair && equality) {
                    return;
                }

                if (L.kind != TyKind::Str || R.kind != TyKind::Str){
                    err(std::string("cannot compare '") + L.show() + "' with '"
                        + R.show() + "' -- one side is string, the other is not (O_o)\n"
                        + "  (hint: cast with '(string)', or use 'is null' for null checks)",
                        "mixed comparison");
                    return;
                }
                if (L.nullable || R.nullable){
                    wrn("comparing nullable strings: null is treated as \"\"", "type");
                }
                return;
            }
            const bool numL = (L.kind == TyKind::Num || L.kind == TyKind::Chr);
            const bool numR = (R.kind == TyKind::Num || R.kind == TyKind::Chr);
            if (!((numL && numR) || L.kind == R.kind)){
                err(std::string("cannot compare '") + L.show() + "' with '"
                    + R.show() + "'  (o_O)", "cast one side first");
            }
            return;
        }

        // ============ ?& || ============
        if (op == TokenType::AmpAmp || op == TokenType::PipePipe){
            auto sideOk = [](const TyInfo& T){
                return T.kind == TyKind::Bool || T.kind == TyKind::Num
                    || T.kind == TyKind::Chr;
            };
            if (!sideOk(L) || !sideOk(R)){
                wrn(std::string("logical operator '") + opSymbol(op)
                    + "' used on '" + L.show() + "' and '" + R.show()
                    + "' -- result may not be what you expect (~_~)", "type");
            }
            return;
        }

        // ============ ? | ^ << >> ============
        if (op == TokenType::Amp || op == TokenType::Pipe || op == TokenType::Caret ||
            op == TokenType::Shl || op == TokenType::Shr){
            auto sideOk = [](const TyInfo& T){
                return T.kind == TyKind::Num || T.kind == TyKind::Chr
                    || T.kind == TyKind::Bool;
            };
            if (!sideOk(L) || !sideOk(R)){
                err(std::string("bitwise operator '") + opSymbol(op)
                    + "' expects integers, got '" + L.show() + "' and '"
                    + R.show() + "'  (o_O)", "cast to int first");
            }
            return;
        }
    }

    void checkNullCoalesce(const std::shared_ptr<NullCoalesceNode>& node) {
        if (!node || !node->left) return;

        const std::string leftType = inferTypeExpr(node->left);

        if (leftType.empty() || leftType == "?" || leftType == "any") return;
        if (!leftType.empty() && leftType.back() == '?') return;

        const int line = node->line > 0 ? node->line : 1;
        const int col = node->col >= 0 ? node->col : 0;
        const std::string nullCoalesceOp = "?" "?";

        reportTypeError(
            "null-coalescing operator '" + nullCoalesceOp + "' requires a nullable left operand, but got '" + leftType + "'",
            line,
            col,
            2,
            "remove '" + nullCoalesceOp + "' because the left expression cannot be null"
        );
    }

    // -------------------- 4. += ?--------------------
    //  ?a = a op b?
    // --------------------------------------------------------------------
    void checkCompoundAssign(const std::shared_ptr<AssignmentNode>& a){
        if (!a || !a->isCompound) return;

        // ?target ?
        std::string lhsName = a->name;
        if (lhsName.empty()){
            if (auto v = std::dynamic_pointer_cast<VariableNode>(a->target))
                lhsName = v->name;          // ??AssignmentNode ?target ?
        }
        if (lhsName.empty()) return;

        std::string dstType = chkLookup(lhsName);
        if (dstType.empty() && _chkScopes.empty()){
            dstType = lookupVarType(lhsName);
            if (dstType.empty() || dstType == "?"){
                auto it = _parseVarTypes.find(lhsName);
                if (it != _parseVarTypes.end()) dstType = it->second;
            }
        }
        if (dstType.empty()) return;      // ??

        TyInfo L = classifyTy(dstType);
        TyInfo R = classifyTy(inferTypeExpr(a->value));
        if (L.kind == TyKind::Unknown || R.kind == TyKind::Unknown) return;

        const int line = (a->line > 0) ? a->line : 1;
        const int col  = inferCol(line, lhsName);
        const int len  = (int)lhsName.size();

        auto err = [&](const std::string& msg, const std::string& hint){
            reportTypeError(msg, line, col, len, hint);
        };

        if (a->compoundOp == "+="){
            if (L.kind == TyKind::Str && R.kind != TyKind::Str){
                if (R.nullable){
                    warn(line, "implicit concat via '+=': '" + R.full
                         + "' may be null -- null becomes \"\"", col, len, "type");
                    return;
                }
                err("cannot add '" + R.show() + "' to string variable '" + lhsName
                    + "'\n  (hint: " + lhsName + " += (string)" + R.base + ";)",
                    "need explicit (string) cast");
                return;
            }
            if (L.kind == TyKind::Num && R.kind == TyKind::Str){
                err("cannot add string to numeric variable '" + lhsName + "'  (o_O)",
                    "convert the string first, e.g. int(s)");
            }
            return;
        }

        if (a->compoundOp == "-=" || a->compoundOp == "*=" ||
            a->compoundOp == "/=" || a->compoundOp == "%="){
            if (L.kind == TyKind::Str || R.kind == TyKind::Str){
                err("operator '" + a->compoundOp + "' cannot be used with string", "");
            }
        }
    }

    // -------------------- 5. ?AST ?--------------------
    //  ?parse() ?typeCheckProgram
    //  ?inlineFile ?subParser.parse()?
    // --------------------------------------------------------------------
    // -------------------- 5. ?--------------------
    //  ?/ ?/ lambda / ??params ?
    //  reach ??
    //  ??"?" ??
    // --------------------------------------------------------------------
    // Dict ?key ??key ?_hash_ ?_lt_?
    // ?C++ ?std::map ?
    void validateDictKeyType(const std::string& type, int line){
        auto lt = type.find('<');
        if (lt == std::string::npos) return;
        std::string head = type.substr(0, lt);
        auto dot = head.rfind('.');
        if (dot != std::string::npos) head = head.substr(dot + 1);
        auto colon = head.rfind("::");
        if (colon != std::string::npos) head = head.substr(colon + 2);
        if (head != "Dict" && head != "FinalDict") return;

        auto args = extractTypeArgs(type);
        if (args.size() != 2) return;
        std::string key = lastTypeSegment(args[0]);
        auto kdot = key.rfind('.');
        if (kdot != std::string::npos) key = key.substr(kdot + 1);
        if (key.empty() || key == "?" || key == "any") return;
        if (key == "string" || key == "char" || key == "bool" ||
            isIntegerType(key) || key == "float" || key == "double") return;
        auto it = _classMembers.find(key);
        if (it == _classMembers.end()) return;   // ?
        const auto& members = it->second;
        if (members.count("_hash_") == 0 && members.count("_lt_") == 0) {
            throwAtLine(EX_TYPE,
                "Dict key type '" + args[0] + "' is not orderable/hashable; "
                "use string/int as the key, or define _hash_() on the class",
                line);
        }
    }

    void checkExprTypes(const AstNodePtr& node){
        if (!node) return;
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
            if (ns->alreadyTypeChecked) return;
        }

        if (auto member = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            checkBuiltinMemberAccess(member);
        }

        checkPrivateMethodAccess(node);

        // ---- ?----
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            chkPush();
            for (const auto& p : fn->params) {
                chkDeclare(p.name, p.isVariadic ? ("List<" + p.type + ">") : p.type);
            }
            if (fn->body) {
                walkBlockForTypes(fn->body);
            }
            chkPop();
            return;
        }

        // ---- ?----
        if (auto nf = std::dynamic_pointer_cast<NestedFunctionNode>(node)){
            chkPush();
            for (const auto& p : nf->params) chkDeclare(p.name, p.isVariadic ? ("List<" + p.type + ">") : p.type);
            if (nf->body) walkBlockForTypes(nf->body);
            chkPop();
            return;
        }

        // ---- lambda ----
        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            chkPush();
            for (const auto& p : lam->params) chkDeclare(p.name, p.type);
            if (lam->body) walkBlockForTypes(lam->body);
            chkPop();
            return;
        }

        // ---- ?+ ?----
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)) {
            const std::string savedClassName = _currentClassName;
            _currentClassName = cls->name;

            chkPush();

            for (const auto& f : cls->fields) {
                chkDeclare(f.name, f.typeName);
            }

            for (const auto& m : cls->methods) {
                chkPush();

                for (const auto& p : m.params) {
                    chkDeclare(p.name, p.isVariadic ? ("List<" + p.type + ">") : p.type);
                }

                if (m.body) {
                    walkBlockForTypes(m.body);
                }

                chkPop();
            }

            chkPop();
            _currentClassName = savedClassName;
            return;
        }

        // ---- ?----
        if (auto vd = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            validateDictKeyType(vd->typeName, vd->line);
            for (const auto& nm : vd->names) chkDeclare(nm, vd->typeName);
            for (const auto& c : getChildren(vd)) checkExprTypes(c);
            return;
        }

        // ---- foreach?----
        if (auto fe = std::dynamic_pointer_cast<ForeachNode>(node)){
            // foreach  ?C++ ?_begin_ ?
            for (const auto& v : fe->vars){
                if (!v.iterable) continue;
                std::string iterType;
                // iadic ?int64?
                // ?double/int?
                if (auto vn = std::dynamic_pointer_cast<VariableNode>(v.iterable)) {
                    std::string declared = chkLookup(vn->name);
                    if (declared.empty()) {
                        auto it = _parseVarTypes.find(vn->name);
                        if (it != _parseVarTypes.end()) declared = it->second;
                    }
                    if (!declared.empty()) iterType = declared;
                }
                if (iterType.empty()) {
                    try {
                        iterType = inferExprType(v.iterable);
                    } catch (const CompileError&) {
                        // ?foreach ?
                        // ?range?
                        // ?
                        continue;
                    }
                }
                bool iterable =
                    iterType.rfind("List<", 0) == 0 ||
                    iterType.rfind("FinalList<", 0) == 0 ||
                    iterType.rfind("Dict<", 0) == 0 ||
                    iterType.rfind("FinalDict<", 0) == 0 ||
                    iterType.rfind("tuple<", 0) == 0 ||
                    iterType == "string" || iterType == "?" || iterType.empty() ||
                    classHasMagic(iterType, "_begin_");
                if (!iterable) {
                    int ln = v.line > 0 ? v.line : (fe->srcLine >= 0 ? fe->srcLine : 1);
                    int col = v.col > 0 ? v.col : 0;
                    int len = v.len > 0 ? v.len : 1;
                    throw CompileError(EX_TYPE,
                        "foreach expression must be iterable, got '" + iterType +
                        "'; use range(n) for index loops",
                        _fileName, getLine(ln), ln, col, len > 0 ? len : 1,
                        "invalid foreach");
                }
            }
            chkPush();
            for (const auto& v : fe->vars){
                std::string t = v.type;
                // ??foreach ?X1117?1?
                //   `int? n` ???int ?nullable ?
                if (fe->vars.size() == 1 && !t.empty() && t.back() == '?'){
                    t.pop_back();
                }
                chkDeclare(v.name, t);
            }
            for (const auto& c : getChildren(fe)) checkExprTypes(c);
            chkPop();
            return;
        }

        // ---- ?----
        if (auto bin = std::dynamic_pointer_cast<BinaryNode>(node))
            checkBinaryTypes(bin);
        if (auto as = std::dynamic_pointer_cast<AssignmentNode>(node))
            checkCompoundAssign(as);
        if (auto coalesce =
                std::dynamic_pointer_cast<NullCoalesceNode>(node)) {
            checkNullCoalesce(coalesce);
        }

        // ---- ?----
        for (const auto& c : getChildren(node))
            checkExprTypes(c);
    }

    void walkBlockForTypes(const std::shared_ptr<BlockNode>& blk){
        if (!blk) return;
        chkPush();
        for (const auto& s : blk->statements) checkExprTypes(s);
        chkPop();
    }

    bool isContainerStart(TokenType type) const {
        if (type == TokenType::KwList || type == TokenType::KwFinalList ||
            type == TokenType::KwDict || type == TokenType::KwFinalDict ||
            type == TokenType::KwTuple) return true;
            
        // ??Reactive ?List ?
        if (type == TokenType::Identifier && current().value == "Reactive") return true;
        
        return false;
    }

    // ?interface ?override
    void markAndCheckInterfaces(ClassNode& cls){
        // 1. ?
        std::set<std::string> classMethods;
        for (const auto& m : cls.methods){
            classMethods.insert(m.name);
        }

        // 2. ?interface?
        for (const auto& base : cls.bases){
            auto it = _interfaceMethods.find(base);
            if (it == _interfaceMethods.end()){
                // ??"::" ?"." ?
                std::string shortBase = base;
                auto pc = shortBase.rfind("::");
                auto pd = shortBase.rfind('.');
                if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                    shortBase = shortBase.substr(pc + 2);
                } else if (pd != std::string::npos){
                    shortBase = shortBase.substr(pd + 1);
                }
                it = _interfaceMethods.find(shortBase);
            }
            if (it == _interfaceMethods.end()) { continue; }

            const std::set<std::string>& ifaceMs = it->second;
            for (const auto& mname : ifaceMs){
                if (classMethods.count(mname) == 0){
                    throwAtLine(EX_TYPE,
                          "Class '" + cls.name + "' does not implement "
                          "interface method '" + base + "." + mname + "()'  |/-~-|||",
                          cls.line);
                }
            }
        }

        // 3. ?override
        for (auto& m : cls.methods){
            for (const auto& base : cls.bases){
                auto it = _interfaceMethods.find(base);
                if (it == _interfaceMethods.end()){
                    std::string shortBase = base;
                    auto pc = shortBase.rfind("::");
                    auto pd = shortBase.rfind('.');
                    if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                        shortBase = shortBase.substr(pc + 2);
                    } else if (pd != std::string::npos){
                        shortBase = shortBase.substr(pd + 1);
                    }
                    it = _interfaceMethods.find(shortBase);
                }
                if (it == _interfaceMethods.end()) { continue; }
                if (it->second.count(m.name) > 0){
                    m.isOverride = true;
                    break;
                }
            }
        }
    }

    void markAndCheckAbstractMethods(ClassNode& cls){
        // ?
        std::set<std::string> classMethods;
        for (const auto& m : cls.methods){
            classMethods.insert(m.name);
        }

        // ?abstract ?
        for (const auto& base : cls.bases){
            // base E?"vox_mod_Code_x::Foo" / "screen.Foo" / "Foo"?
            std::string shortBase = base;
            auto pc = shortBase.rfind("::");
            auto pd = shortBase.rfind('.');
            if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                shortBase = shortBase.substr(pc + 2);
            } else if (pd != std::string::npos){
                shortBase = shortBase.substr(pd + 1);
            }

            auto it = _abstractClassMethods.find(base);
            if (it == _abstractClassMethods.end()){
                it = _abstractClassMethods.find(shortBase);
            }
            if (it == _abstractClassMethods.end()) continue;

            const std::set<std::string>& absMs = it->second;
            for (const auto& mname : absMs){
                if (classMethods.count(mname) == 0 && !cls.isAbstract){
                    throwAtLine(EX_TYPE,
                          "Class '" + cls.name + "' must implement abstract method '"
                          + shortBase + "." + mname + "()'",
                          cls.line);
                }
            }
        }

        // ?override
        for (auto& m : cls.methods){
            for (const auto& base : cls.bases){
                std::string shortBase = base;
                auto pc = shortBase.rfind("::");
                auto pd = shortBase.rfind('.');
                if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                    shortBase = shortBase.substr(pc + 2);
                } else if (pd != std::string::npos){
                    shortBase = shortBase.substr(pd + 1);
                }

                auto it = _abstractClassMethods.find(base);
                if (it == _abstractClassMethods.end()){
                    it = _abstractClassMethods.find(shortBase);
                }
                if (it == _abstractClassMethods.end()) continue;
                if (it->second.count(m.name) > 0){
                    m.isOverride = true;
                    break;
                }
            }
        }
    }

    bool startsDeclaration() const {
        if (check(TokenType::KwConst)) return true;
        if (check(TokenType::KwWeak)) return true;
        if (check(TokenType::KwAsync)) return true;
        if (isContainerStart(current().type)) return true;

        if (isTypeKeyword(current().type)){
            if (peek(1).type == TokenType::Identifier) return true;
            if (peek(1).type == TokenType::Question && peek(2).type == TokenType::Identifier) return true;
            if (peek(1).type == TokenType::LBracket && peek(2).type == TokenType::RBracket && peek(3).type == TokenType::Identifier) return true;
            
            // ??int(int) doubler
            if (peek(1).type == TokenType::LParen) {
                std::size_t i = 1;
                int depth = 0;
                while (_pos + i < _tokens.size()) {
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::END) return false;
                    if (t == TokenType::LParen) depth++;
                    else if (t == TokenType::RParen) {
                        depth--;
                        if (depth == 0) { i++; break; }
                    }
                    i++;
                }
                while (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Question) i++;
                if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Identifier) return true;
            }
            return false;
        }

        if (check(TokenType::Identifier)){
            std::size_t i = 1;

            // 1. ?.Identifier ?
            while (_pos + i + 1 < _tokens.size() &&
                _tokens[_pos + i].type == TokenType::Dot &&
                _tokens[_pos + i + 1].type == TokenType::Identifier){
                i += 2;
            }

            // 2. ?<...> ?
            if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Less){
                int depth = 1;
                i++;
                while (_pos + i < _tokens.size() && depth > 0){
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::Less) depth++;
                    else if (t == TokenType::Greater) depth--;
                    else if (t == TokenType::Shr) depth -= 2;
                    else if (t == TokenType::END) return false;
                    i++;
                }
                if (depth != 0) return false;
            }

            // 3. ?? 
            while (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Question) {
                i++;
            }

            // 4. ?eName identifier
            if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Identifier) return true;

            // 5. ?eName[] identifier
            if (_pos + i + 2 < _tokens.size() &&
                _tokens[_pos + i].type == TokenType::LBracket &&
                _tokens[_pos + i + 1].type == TokenType::RBracket &&
                _tokens[_pos + i + 2].type == TokenType::Identifier) return true;

            // 6. ?eName(...) identifier (?
            if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::LParen){
                int depth = 0;
                while (_pos + i < _tokens.size()){
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::END) return false;
                    if (t == TokenType::LParen) depth++;
                    else if (t == TokenType::RParen){
                        depth--;
                        if (depth == 0){
                            i++;
                            break;
                        }
                    }
                    i++;
                }

                while (_pos + i < _tokens.size() &&
                       _tokens[_pos + i].type == TokenType::Question){
                    i++;
                }

                if (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Identifier){
                    // Distinguish a function-type variable declaration such as
                    // `List<any>() t = ...` from a call expression followed by
                    // the next statement, e.g. `Debug.log("x")\nDebug.log("y");`.
                    // Without checking what follows the candidate name, the
                    // second Identifier made the whole call look like a
                    // declaration and hid the real missing-semicolon error.
                    std::size_t afterName = _pos + i + 1;
                    if (afterName >= _tokens.size()) return false;
                    const TokenType nt = _tokens[afterName].type;
                    if (nt == TokenType::Equal || nt == TokenType::Semicolon ||
                        nt == TokenType::Comma || nt == TokenType::Colon ||
                        nt == TokenType::ArrowRight) {
                        return true;
                    }
                    if (nt == TokenType::LParen) {
                        // A declaration returning a function type:
                        // `Foo(int) make(...) { ... }`. Require a body (or arrow
                        // body) so a following call statement cannot match.
                        int d = 0;
                        std::size_t j = afterName;
                        while (j < _tokens.size()) {
                            TokenType tt = _tokens[j].type;
                            if (tt == TokenType::LParen) d++;
                            else if (tt == TokenType::RParen) {
                                d--;
                                if (d == 0) { j++; break; }
                            } else if (tt == TokenType::END) {
                                return false;
                            }
                            j++;
                        }
                        return j < _tokens.size() &&
                               (_tokens[j].type == TokenType::LBrace ||
                                _tokens[j].type == TokenType::ArrowRight);
                    }
                    return false;
                }
            }
        }

        return false;
    }
    
    // ??lambda ? ... ) =>
    bool isLambdaAhead() const {
        std::size_t i = 1;
        // ?.Identifier ?
        while (_pos + i + 1 < _tokens.size() &&
               _tokens[_pos + i].type == TokenType::Dot &&
               _tokens[_pos + i + 1].type == TokenType::Identifier) {
            i += 2;
        }
        // ?<...> ?
        if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Less) {
            int depth = 1;
            i++;
            while (_pos + i < _tokens.size() && depth > 0) {
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::Less) depth++;
                else if (t == TokenType::Greater) depth--;
                else if (t == TokenType::Shr) depth -= 2;
                else if (t == TokenType::END) return false;
                i++;
            }
        }
        // ?(
        if (_pos + i >= _tokens.size() || _tokens[_pos + i].type != TokenType::LParen) return false;
        
        // ?
        int depth = 0;
        std::size_t j = _pos + i;
        while (j < _tokens.size()) {
            if (_tokens[j].type == TokenType::LParen) depth++;
            else if (_tokens[j].type == TokenType::RParen) {
                depth--;
                if (depth == 0) break;
            }
            j++;
        }
        // ?=>
        return (j + 1 < _tokens.size() && _tokens[j + 1].type == TokenType::Arrow);
    }

    // ??MemberAccessNode / VariableNode ?Vox ?
    static std::string pathTextOf(const AstNodePtr& node){
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            return v->name;
        }
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            std::string base = pathTextOf(m->object);
            if (base.empty()) return "";
            return base + "." + m->member;
        }
        return "";
    }

    static std::string lastSegment(const std::string& name){
        auto dot = name.rfind('.');
        return (dot == std::string::npos) ? name : name.substr(dot + 1);
    }

    // ??namespace?
    //   ?""        ??
    //   ?"ns"      ??namespace?"::" + name
    //   ?nullopt   ??
    //   ?namespace ???
    // ?meNode / Lib.gameNode?
    std::set<std::string> dedupeNamespacesByFile(const std::set<std::string>& nss) const {
        if (nss.size() <= 1) return nss;
        std::string file;
        for (const auto& ns : nss){
            auto it = _nsFile.find(ns);
            if (it == _nsFile.end() || it->second.empty()) return nss;
            if (file.empty()) file = it->second;
            else if (file != it->second) return nss;
        }
        return std::set<std::string>{ *nss.begin() };
    }

    // ????
    std::shared_ptr<NamespaceNode> reuseNamespaceForFile(
            const std::string& filePath, const std::string& nsName){
        namespace fs = std::filesystem;
        std::error_code ec;
        std::string canon = fs::weakly_canonical(filePath, ec).string();
        if (ec) canon = filePath;
        auto fit = _fileNs.find(canon);
        if (fit == _fileNs.end() || fit->second == nsName) return nullptr;
        const std::string existing = fit->second;
        _nsAlias[nsName] = existing;
        _importedModules.insert(nsName);
        auto mit = _namespaceMembers.find(existing);
        if (mit != _namespaceMembers.end()) _namespaceMembers[nsName] = mit->second;
        auto nit = _importedNsNodes.find(existing);
        if (nit != _importedNsNodes.end()){
            _importedNsNodes[nsName] = nit->second;
            return nit->second;
        }
        return nullptr;
    }

    // ?importAll ?/ ?
    bool isImportAllForNs(const std::string& ns) const {
        if (_importAllNs.count(ns)) return true;
        auto it = _nsFile.find(ns);
        if (it == _nsFile.end() || it->second.empty()) return false;
        for (const auto& other : _importAllNs){
            auto oit = _nsFile.find(other);
            if (oit != _nsFile.end() && oit->second == it->second) return true;
        }
        return false;
    }

    std::optional<std::string> resolveClassNamespace(
        const std::string& shortName, int line) const
    {
        auto it = _classToNamespace.find(shortName);
        if (it == _classToNamespace.end()) return std::nullopt;
        auto nss = dedupeNamespacesByFile(it->second);
        // ??
        if (!_moduleKey.empty() && nss.count(_moduleKey)) return _moduleKey;
        if (nss.count("")) return std::string("");
        auto fromOwner = _fromImportedNames.find(shortName);
        if (fromOwner != _fromImportedNames.end()) {
            for (const auto& ns : nss) {
                if (fromOwner->second.count(ns)) return ns;
            }
        }
        if (nss.size() == 1) return *nss.begin();

        std::string alts;
        for (const auto& ns : nss){
            if (!alts.empty()) alts += ", ";
            if (ns.empty()) alts += shortName;
            else            alts += displayTypeName(ns + "::" + shortName);
        }
        std::string suggest = displayTypeName(*nss.begin() + "::" + shortName);
        std::string msg = "class '" + shortName + "' is ambiguous -exists in: "
                        + alts
                        + "\n  (hint: write the fully-qualified name, e.g. '"
                        + suggest + "')";
        std::string lineStr = getLine(line);
        int col = (int)lineStr.find(shortName);
        if (col < 0) col = 0;
        throw CompileError(EX_NAME, msg, _fileName, lineStr, line,
                           col, (int)shortName.size(), "ambiguous class");
    }

    // ??"s::A" ?"s.A"?vox_mod_ ?
    static std::string displayTypeName(const std::string& t){
        if (t.empty()) return t;

        // ?1. ?
        if (t.back() == '?'){
            return displayTypeName(t.substr(0, t.size() - 1)) + "?";
        }

        // ?2. 1ist<X> / Dict<K,V> / Task<X> ...
        auto lt = t.find('<');
        if (lt != std::string::npos && t.back() == '>'){
            std::string base  = t.substr(0, lt);
            std::string inner = t.substr(lt + 1, t.size() - lt - 2);

            // ?
            std::vector<std::string> parts;
            int depth = 0;
            std::size_t start = 0;
            for (std::size_t i = 0; i < inner.size(); ++i){
                char c = inner[i];
                if (c == '<' || c == '(') depth++;
                else if (c == '>' || c == ')') depth--;
                else if (c == ',' && depth == 0){
                    parts.push_back(inner.substr(start, i - start));
                    start = i + 1;
                }
            }
            parts.push_back(inner.substr(start));

            std::string displayInner;
            for (std::size_t i = 0; i < parts.size(); ++i){
                if (i > 0) displayInner += ", ";
                displayInner += displayTypeName(trim(parts[i]));
            }
            return displayTypeName(base) + "<" + displayInner + ">";
        }

        if (t.find("::") == std::string::npos) return t;

        // ?3. ?vox_mod_ _mod_Code ?Code_mod_Code_window ?window?
        auto pos = t.rfind("::");
        std::string ns     = t.substr(0, pos);
        std::string member = t.substr(pos + 2);

        std::string displayNs = ns;
        if (displayNs.compare(0, 8, "vox_mod_") == 0){
            displayNs = displayNs.substr(8);
            if (displayNs.compare(0, 5, "Code_") == 0) displayNs = displayNs.substr(5);
            for (char& c : displayNs) if (c == '_') c = '.';
        }
        return displayNs + "." + member;
    }

    // ??"s::e" / "vox_mod_Code_window::e" ?
    //   ?"s.e" / "window.e"?
    //   ?_namespaceAliases ?
    //   ?`window` ?`Code.window`?fallback ?
    //   displayTypeName ?"::" ?"." ?
    std::string displaySignalName(const std::string& s) const {
        if (s.empty()) return s;
        auto pos = s.find("::");
        if (pos != std::string::npos){
            std::string ns     = s.substr(0, pos);
            std::string member = s.substr(pos + 2);
            std::string bestAlias;
            for (const auto& kv : _namespaceAliases){
                if (kv.second == ns){
                    if (bestAlias.empty() || kv.first.size() < bestAlias.size()){
                        bestAlias = kv.first;
                    }
                }
            }
            if (!bestAlias.empty()) return bestAlias + "." + member;
        }
        return displayTypeName(s);
    }

    // Turn a resolved call/class name such as `vox_mod_Code_window.init` or
    // `vox_mod_Code_window::Window` back into the Vox-facing name used in
    // diagnostics (`window.init` / `window.Window`).
    std::string displayCallName(std::string raw) const {
        for (std::size_t i = 0; i + 1 < raw.size(); ++i){
            if (raw[i] == '.' && raw[i + 1] != '.'){
                raw[i] = ':';
                raw.insert(i + 1, ":");
                ++i;
            }
        }
        return displayTypeName(raw);
    }

    // ??vox_mod_Code_dynamic?dynamic?
    //   ?
    //     1. ?_namespaceAliases?'.' ?
    //        ?'dynamic' ?'Code.dynamic' ?'dynamic'?
    //     2. ???'vox_mod_Code_' / 'vox_mod_' ?'_' ?'.'
    //        'vox_mod_Code_dynamic'      ?'dynamic'
    //        'vox_mod_Code_window_ui'    ?'window.ui'
    //     3. ?'vox_mod_'??displayTypeName ?
    std::string displayNamespaceName(const std::string& ns) const {
        if (ns.empty()) return ns;

        // ?`window.vox_mod_Code` ?
        std::string canonical = ns;
        auto vm = canonical.rfind("vox_mod_");
        if (vm != std::string::npos && vm > 0) canonical = canonical.substr(vm);

        if (canonical.find("vox_mod_") == std::string::npos) {
            return displayTypeName(canonical);
        }

        // 1. ?
        std::string bestQualified;
        std::string bestShort;
        for (const auto& kv : _namespaceAliases){
            if (kv.second != canonical) continue;
            if (kv.first.empty()) continue;
            if (kv.first.find('.') != std::string::npos){
                if (bestQualified.empty() || kv.first.size() < bestQualified.size()){
                    bestQualified = kv.first;
                }
            } else {
                if (bestShort.empty() || kv.first.size() < bestShort.size()){
                    bestShort = kv.first;
                }
            }
        }
        if (!bestQualified.empty()) return bestQualified;
        if (!bestShort.empty())     return bestShort;

        // 2. ?+ '_' ?'.'
        std::string r = canonical;
        if (r.compare(0, 8, "vox_mod_") == 0) r = r.substr(8);
        if (r.compare(0, 5, "Code_") == 0)    r = r.substr(5);
        for (char& c : r) if (c == '_') c = '.';
        return r;
    }

    // ---------------- ?----------------
    // ?""
    std::string findFile(const std::string& rel) const {
        namespace fs = std::filesystem;
        std::vector<std::string> bases;
        if (!_baseDir.empty()) bases.push_back(_baseDir);
        for (const auto& d : _searchDirs) bases.push_back(d);
        bases.push_back(".");   // ?

        for (const auto& base : bases){
            fs::path p = fs::path(base) / rel;
            std::error_code ec;
            if (fs::exists(p, ec) && fs::is_regular_file(p, ec)){
                return p.string();
            }
        }
        return "";
    }

    // ?_init_.v / _init_.voxs / ?v
    std::vector<std::string> findInitFiles(const std::string& relDir) const {
        namespace fs = std::filesystem;
        std::vector<std::string> bases;
        if (!_baseDir.empty()) bases.push_back(_baseDir);
        for (const auto& d : _searchDirs) bases.push_back(d);
        bases.push_back(".");

        // ?"Code.window.ui" -> "ui"
        std::string shortName = relDir;
        auto lastSlash = shortName.rfind('/');
        if (lastSlash != std::string::npos) shortName = shortName.substr(lastSlash + 1);

        for (const auto& base : bases){
            fs::path dirPath = fs::path(base) / relDir;
            std::error_code ec;
            if (!fs::is_directory(dirPath, ec)) continue;

            std::vector<std::string> result;
            
            // 1. ?_init_.v / _init_.voxs
            for (const auto& initName : {"_init_.v", "_init_.voxs"}){
                fs::path initPath = dirPath / std::string(initName);
                if (fs::exists(initPath, ec) && fs::is_regular_file(initPath, ec)){
                    result.push_back(initPath.string());
                }
            }
            
            // 2. ??expand/expand.v
            if (result.empty()){
                for (const auto& ext : {".v", ".voxs"}){
                    fs::path sameNamePath = dirPath / (shortName + ext);
                    if (fs::exists(sameNamePath, ec) && fs::is_regular_file(sameNamePath, ec)){
                        result.push_back(sameNamePath.string());
                    }
                }
            }

            if (!result.empty()) return result;
        }
        return {};
    }

    // ---------------- ?----------------
    // ??1 = le?
    int builtinContainerArity(const std::string& base) const {
        std::string shortBase = base;
        auto ns = shortBase.rfind("::");
        if (ns != std::string::npos) shortBase = shortBase.substr(ns + 2);
        auto dot = shortBase.rfind('.');
        if (dot != std::string::npos) shortBase = shortBase.substr(dot + 1);
        if (shortBase == "Point") return isPointTypeName(base + "<int>") ? 1 : -1;
        if (shortBase == "List" || shortBase == "FinalList" || shortBase == "Reactive") return 1;
        if (shortBase == "Dict" || shortBase == "FinalDict")                      return 2;
        return -1;
    }

    // ??
    static int countTopLevelTypeArgs(const std::string& inner){
        if (inner.empty()) return 0;
        int depth = 0, n = 1;
        for (char c : inner){
            if (c == '<' || c == '(' || c == '[')      depth++;
            else if (c == '>' || c == ')' || c == ']') depth--;
            else if (c == ',' && depth == 0)           n++;
        }
        return n;
    }

    std::string parseTypeName(bool stopAtLParen = false){
        // ?7?
        const int tnLine = current().line;
        const int tnCol  = current().col;
        bool isReactiveAttr = false;
        if (check(TokenType::At)) {
            advance(); // @
            if (check(TokenType::Identifier) && current().value == "reactive") {
                advance();
                isReactiveAttr = true;
            }
        }
        std::string tn;

        const std::string startTypeLex = current().value;
        if (_hiddenTypeNames.count(startTypeLex) && !_typeAliases.count(startTypeLex)) {
            throw CompileError(EX_NAME,
                "type name '" + startTypeLex + "' is no longer available after 'using' rename",
                _fileName, getLine(tnLine), tnLine, tnCol, (int)startTypeLex.size(),
                "renamed type");
        }
        bool aliasResolved = false;
        if (check(TokenType::Identifier)) {
            auto tai = _typeAliases.find(current().value);
            if (tai != _typeAliases.end()) {
                tn = tai->second;
                advance();
                aliasResolved = true;
            }
        }

        if (!aliasResolved) {
        if (isContainerStart(current().type)){
            tn = advance().value;
            if (tn == "tuple" && check(TokenType::LBracket)) {
                // ?S?tuple[...] ?
                advance(); // [
                tn += "<";
                if (!check(TokenType::RBracket)) {
                    tn += parseTypeName();
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                    }
                }
                eat(TokenType::RBracket);
                tn += ">";
            } else if (check(TokenType::Less)){
                advance();
                tn += "<" + parseTypeName();
                while (match(TokenType::Comma)){
                    tn += ", " + parseTypeName();
                }
                eatGreater();
                tn += ">";
            }
            // ??List<int>(...)
            if (!stopAtLParen && check(TokenType::LParen)){
                advance();   // (
                tn += "(";
                if (!check(TokenType::RParen)){
                    tn += parseTypeName();
                    if (check(TokenType::Identifier)){
                        advance();
                    }
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                        if (check(TokenType::Identifier)){
                            advance();
                        }
                    }
                }
                eat(TokenType::RParen);
                tn += ")";
            }
        } else if (isTypeKeyword(current().type)){
            tn = advance().value;
            // ?1ReturnType(ParamType1 [name1], ParamType2 [name2], ...)
            if (!stopAtLParen && check(TokenType::LParen)){
                advance();   // (
                tn += "(";
                if (!check(TokenType::RParen)){
                    tn += parseTypeName();
                    if (check(TokenType::Identifier)){
                        advance();
                    }
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                        if (check(TokenType::Identifier)){
                            advance();
                        }
                    }
                }
                eat(TokenType::RParen);
                tn += ")";
            }
            // ??Foo<List<int>> A?
            if (check(TokenType::Less)){
                advance();
                tn += "<";
                tn += parseTypeName();
                while (match(TokenType::Comma)){
                    tn += ", " + parseTypeName();
                }
                eatGreater();
                tn += ">";
            }
        } else if (check(TokenType::Identifier)){
            const int firstLine = current().line;      // ? advance
            const int firstCol  = current().col;
            std::string first = advance().value;

            // 7417?
            auto it = _namespaceAliases.find(first);
            if (it != _namespaceAliases.end()){
                // ??
                auto ait = _ambiguousAliases.find(first);
                if (ait != _ambiguousAliases.end()){
                    std::string alts;
                    for (const auto& cand : ait->second){
                        if (!alts.empty()) alts += " / ";
                        alts += displayNamespaceName(cand);
                    }
                    raise(EX_NAME,
                        "'" + first + "' is ambiguous -candidates: " + alts + ".\n"
                        "  (hint: use the fully-qualified name, e.g. 'window.ui.X' or 'extension.ui.X')",
                        current().line);
                }
                tn = it->second;
            } else {
                tn = first;
            }

            // ??Vox ??
            std::string rawPath = first;

            // ??
            bool pathResolved =
                   (it != _namespaceAliases.end())
                || _knownNamespaces.count(first) > 0
                || _knownClasses.count(first)    > 0
                || _knownInterfaces.count(first) > 0
                || _knownEnums.count(first)      > 0
                || _knownExceptions.count(first) > 0
                || _templateParams.count(first)  > 0;
            bool hadDot = false;

            // ?a.b.c ?
            while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier){
                hadDot = true;
                advance();  // ?.
                Token seg = advance();

                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()){
                    tn = aliasIt->second;
                    rawPath = candidate;
                    pathResolved = true;
                    continue;
                }

                tn += "::" + seg.value;
                rawPath = candidate;
            }

            // ?`edit.Literal` ?edit ???
            //   ?edit::Literal(...) ?g++ ?"has not been declared"
            if (hadDot && !pathResolved &&
                first != "std" && first != "vox"){
                raise(EX_NAME,
                      "'" + first + "' is not a known namespace, class, or alias\n"
                      "  (hint: import it first, e.g. 'using Code." + first + ";' "
                      "or 'using Code." + first + ".*;')",
                      firstLine, firstCol,
                      "unknown namespace", (int)first.size());
            }

            // ??
            //   ?math.Random ?random.Random ?
            //   random.v ?`Random now()` E?random.Random?
            //   ?
            if (tn.find("::") == std::string::npos && !_moduleKey.empty()){
                auto localIt = _classToNamespace.find(tn);
                if (localIt != _classToNamespace.end() &&
                    localIt->second.count(_moduleKey)){
                    tn = _moduleKey + "::" + tn;
                }
            }

            // ???X1111?
            //   le ?vox_mod_Code::File
            //   ?tn ?"::" ?
            if (tn.find("::") == std::string::npos){
                auto cit = _classToNamespace.find(tn);
                if (cit != _classToNamespace.end()){
                    const auto& namespaces = cit->second;
                    if (namespaces.count("")){
                        // 
                    } else {
                        std::string pickedNs;
                        auto ownerIt = _fromImportedNames.find(tn);
                        if (ownerIt != _fromImportedNames.end()) {
                            for (const auto& ns : namespaces) {
                                if (ownerIt->second.count(ns)) {
                                    if (!pickedNs.empty() && pickedNs != ns) {
                                        pickedNs.clear();
                                        break;
                                    }
                                    pickedNs = ns;
                                }
                            }
                        }
                        if (!pickedNs.empty()) {
                            tn = pickedNs + "::" + tn;
                        } else if (namespaces.size() == 1){
                        std::string ns = *namespaces.begin();
                        if (!isImportAllForNs(ns) && !isFromImportedName(tn, ns)) {
                            std::string displayNs = ns;
                            std::string bestAlias;
                            for (const auto& kv : _namespaceAliases){
                                if (kv.second == ns){
                                    if (bestAlias.empty() || kv.first.size() < bestAlias.size()){
                                        bestAlias = kv.first;
                                    }
                                }
                            }
                            if (!bestAlias.empty()) displayNs = bestAlias;
                            else {
                                if (displayNs.find("vox_mod_") == 0) displayNs = displayNs.substr(8);
                                if (displayNs.find("Code_") == 0) displayNs = displayNs.substr(5);
                            }
                            // ??.* ?
                            raise(EX_NAME,
                                "class '" + tn + "' is defined in namespace '" + displayNs + "', "
                                "but the namespace is not imported. Add 'using " + displayNs + ".*;' "
                                "or write the fully-qualified name '" + displayNs + "." + tn + "'",
                                current().line);
                        }
                        tn = ns + "::" + tn;
                        } else {
                        // ?namespace ???
                        std::string alts;
                        for (const auto& ns : namespaces){
                            if (!alts.empty()) alts += ", ";
                            alts += displayTypeName(ns) + "." + tn;
                        }
                        raise(EX_NAME,
                            "class name '" + tn + "' is ambiguous -it exists in multiple namespaces: "
                            + alts + "\n  (hint: write the fully-qualified name, e.g. '" +
                            displayTypeName(*namespaces.begin()) + "." + tn + "')",
                            current().line);
                        }
                    }
                }
            }

            // ??<T, U, ...>
            if (check(TokenType::Less)){
                advance();      // <
                tn += "<";
                tn += parseTypeName();
                while (match(TokenType::Comma)){
                    tn += ", " + parseTypeName();
                }
                eatGreater();
                tn += ">";
            }

            // ?11?)  /  T(A, B)
            if (!stopAtLParen && check(TokenType::LParen)){
                advance();   // (
                tn += "(";
                if (!check(TokenType::RParen)){
                    tn += parseTypeName();
                    if (check(TokenType::Identifier)){
                        advance();
                    }
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                        if (check(TokenType::Identifier)){
                            advance();
                        }
                    }
                }
                eat(TokenType::RParen);
                tn += ")";
            }
        } else {
            raise(EX_TYPE, "Expected type name", current().line);
        }
        }

        // ipe[] -> List<Pipe>ipe[][] -> List<List<Pipe>>
        while (check(TokenType::LBracket) &&
               peek(1).type == TokenType::RBracket){
            advance();
            advance();
            tn = "List<" + tn + ">";
        }

        // ?S?T? 1?
        while (match(TokenType::Question)) {
            tn += "?";
        }

        if (isReactiveAttr) {
            tn = "Reactive<" + tn + ">";
        }

        // ??
        //   ?`List<string, int>` ?g++?
        //   ?"'string' was not declared in this scope"?Vox ?
        //   ?List<List<int,int>> ?
        {
            std::string core = tn;
            while (!core.empty() && (core.back() == '?' || core.back() == '&')){
                core.pop_back();
            }

            auto lt = core.find('<');
            if (lt != std::string::npos && core.back() == '>'){
                std::string base = core.substr(0, lt);
                int want = builtinContainerArity(base);
                if (want > 0){
                    int got = countTopLevelTypeArgs(
                                  core.substr(lt + 1, core.size() - lt - 2));
                    if (got != want){
                        throw CompileError(EX_TYPE,
                            "'" + base + "' takes exactly "
                            + std::to_string(want) + " type argument(s), but "
                            + std::to_string(got) + " were given\n"
                            "  e.g. " + (want == 2 ? std::string("Dict<string, int>")
                                                   : (isPointTypeName(base + "<int>") ? std::string("Point<int>")
                                                                      : std::string("List<int>"))),
                            _fileName, getLine(tnLine), tnLine, tnCol,
                            (int)base.size(), "wrong number of type arguments");
                    }
                }
            }
        }

        if (!aliasResolved) {
            std::string hiddenKey = tn;
            while (!hiddenKey.empty() && (hiddenKey.back() == '?' || hiddenKey.back() == '&')) hiddenKey.pop_back();
            if (_hiddenTypeNames.count(hiddenKey)) {
                throw CompileError(EX_NAME,
                    "type name '" + hiddenKey + "' is no longer available after 'using' rename",
                    _fileName, getLine(tnLine), tnLine, tnCol, (int)hiddenKey.size(),
                    "renamed type");
            }
        }

        return tn;
    }

    static std::string sanitizeModuleName(const std::string& moduleName){
        std::string r = "vox_mod_";
        for (char c : moduleName){
            if (c == '.' || c == '/' || c == '\\' || c == ':'){
                r += '_';
            } else if (std::isalnum((unsigned char)c) || c == '_'){
                r += c;
            } else {
                r += '_';
            }
        }
        return r;
    }

    // ?117?
    void registerAlias(const std::string& alias, const std::string& target, int line){
        auto it = _namespaceAliases.find(alias);
        if (it != _namespaceAliases.end() && it->second != target){
            // ??
            _ambiguousAliases[alias].insert(it->second);
            _ambiguousAliases[alias].insert(target);
            return;
        }
        _namespaceAliases[alias] = target;
    }

    // ---------------- using ----------------
    // ?importAll ?
    void insertImportAllWithAlias(const std::string& nsName){
        _importAllNs.insert(nsName);
        auto it = _nsAlias.find(nsName);
        if (it != _nsAlias.end()) _importAllNs.insert(it->second);
    }

    void parseUsing(std::shared_ptr<ProgramNode> program){
        // ????
        //   ?
        collectNewSignatures(program);

        int usingLine = current().line;
        advance(); // using

        // Type alias/rename syntax:
        //   using Alias = ExistingType;   (new short name)
        //   using OriginName = NewName;   (rename an existing type; old name hidden)
        bool hasAliasEqual = false;
        for (std::size_t ti = _pos; ti < _tokens.size(); ++ti) {
            if (_tokens[ti].type == TokenType::Semicolon || _tokens[ti].type == TokenType::END) break;
            if (_tokens[ti].type == TokenType::Equal) { hasAliasEqual = true; break; }
        }
        if (hasAliasEqual) {
            const std::size_t aliasStart = _pos;
            bool lhsIsType = isTypeKeyword(current().type) || isContainerStart(current().type);
            if (!lhsIsType && check(TokenType::Identifier)) {
                const std::string nm = current().value;
                lhsIsType = _typeAliases.count(nm) || _knownClasses.count(nm) ||
                            _knownInterfaces.count(nm) || _knownEnums.count(nm) ||
                            _knownExceptions.count(nm) || _templateParams.count(nm) ||
                            peek(1).type == TokenType::Dot;
            }
            if (lhsIsType) {
                std::string oldType = parseTypeName();
                eat(TokenType::Equal);
                if (!check(TokenType::Identifier)) {
                    raise(EX_SYNTAX, "Expected new type name after '='", usingLine);
                }
                std::string newName = advance().value;
                eat(TokenType::Semicolon);
                std::string oldShort = lastTypeSegment(oldType);
                bool importedRenamed = false;
                if (oldShort != newName) {
                    auto fit = _fromImportedNames.find(oldShort);
                    if (fit != _fromImportedNames.end()) {
                        importedRenamed = true;
                        auto owners = fit->second;
                        _fromImportedNames.erase(fit);
                        auto& dest = _fromImportedNames[newName];
                        dest.insert(owners.begin(), owners.end());
                        for (const auto& owner : owners) {
                            auto nit = _importedNsNodes.find(owner);
                            if (nit == _importedNsNodes.end() || !nit->second) continue;
                            nit->second->renamedImportNames.push_back(oldShort);
                            nit->second->renamedImportAliases.push_back({oldShort, newName});
                        }
                    } else {
                        // Wildcard (using module.*) imports have no per-name
                        // owner map entry. Mark the old short name as renamed
                        // so conflict checking skips it in any namespace that
                        // actually exports it.
                        for (auto& kv : _importedNsNodes) {
                            auto node = kv.second;
                            if (!node || !node->importAll) continue;
                            bool exports = false;
                            for (const auto& st : node->statements) {
                                if (std::dynamic_pointer_cast<NamespaceNode>(st)) continue;
                                for (const auto& en : st->publicExportedNames()) {
                                    if (en == oldShort) { exports = true; break; }
                                }
                                if (exports) break;
                            }
                            if (exports) {
                                importedRenamed = true;
                                node->renamedImportNames.push_back(oldShort);
                                node->renamedImportAliases.push_back({oldShort, newName});
                            }
                        }
                    }
                }
                _typeAliases[newName] = oldType;
                // A plain type rename also hides the original name. When the
                // original was an imported symbol renamed aside to free the
                // short name for another import, leave that short name usable
                // for the later `from ... using OldName;`.
                if (!importedRenamed) {
                    _hiddenTypeNames.insert(oldType);
                    if (!oldShort.empty()) _hiddenTypeNames.insert(oldShort);
                }
                return;
            }
            _pos = aliasStart;
            if (!check(TokenType::Identifier)) {
                raise(EX_SYNTAX, "Expected alias name before '='", usingLine);
            }
            std::string aliasName = advance().value;
            eat(TokenType::Equal);
            std::string targetType = parseTypeName();
            eat(TokenType::Semicolon);
            _typeAliases[aliasName] = targetType;
            return;
        }

        std::vector<Token> parts;
        while (!check(TokenType::Semicolon) && !check(TokenType::END)){
            parts.push_back(advance());
        }
        if (!check(TokenType::Semicolon)){
            raise(EX_SYNTAX, "Expected ';' after 'using'", usingLine);
        }
        eat(TokenType::Semicolon);

        bool importAll = false;
        if (parts.size() >= 2 &&
            parts.back().type == TokenType::Mul &&
            parts[parts.size()-2].type == TokenType::Dot){
            importAll = true;
            parts.pop_back();
            parts.pop_back();
        }

        std::string moduleName;
        for (const auto& p : parts) moduleName += p.value;
        if (moduleName.empty()){
            raise(EX_SYNTAX, "Expected module name after 'using'", usingLine);
        }
        moduleName = normalizeModulePath(moduleName);

        if (moduleName == "Code"){
            importAll = true;
            _userImportedCode = true;
        }
        if (importAll){
            _importAllNs.insert(sanitizeModuleName(moduleName));
        }

        std::string nsName = sanitizeModuleName(moduleName);
        _knownNamespaces.insert(nsName);
        // ??"a.b._init_" ?"a.b"

        
        //   `using Code.window._init_` ?`using Code.window` ?
        const std::string initSuffix = "._init_";
        if (moduleName.size() > initSuffix.size() &&
        moduleName.compare(moduleName.size() - initSuffix.size(),
        initSuffix.size(), initSuffix) == 0){
            moduleName = moduleName.substr(0, moduleName.size() - initSuffix.size());
        }
        
        if (importAll){
            _importAllNs.insert(sanitizeModuleName(moduleName));
        }

        // ?
        registerAlias(lastSegment(moduleName), nsName, usingLine);
        // ??`from window.screen using ...` ?
        _aliasModulePaths[lastSegment(moduleName)] = moduleName;

        // ??
        {
            std::string stripped = moduleName;
            const std::string codePrefix = "Code.";
            if (stripped.size() > codePrefix.size() &&
                stripped.compare(0, codePrefix.size(), codePrefix) == 0){
                stripped = stripped.substr(codePrefix.size());
            }
            if (stripped != lastSegment(moduleName) && !stripped.empty()){
                // ?registerAlias
                registerAlias(stripped, nsName, usingLine);
            }
        }

        _knownNamespaces.insert(nsName);

        std::string basePath = moduleName;
        std::replace(basePath.begin(), basePath.end(), '.', '/');

        processImport(program, moduleName, nsName, basePath, importAll, usingLine);
    }

    // ================= from ... using ... =================
    //  from A using foo;                       ?1?A ?foo?A.foo?
    //  from A using (foo, bar);                ??
    //  from .sub using foo;                    ??
    //  from .. using foo;                      ??
    //  from ../.. using foo;                   ??
    //  from window.screen using Screen;        ?1?
    //  from .sub using *;                      ??using sub.*
    static std::string sanitizeIdent(const std::string& s){
        std::string r;
        for (char c : s){
            if (std::isalnum((unsigned char)c) || c == '_') r += c;
            else r += '_';
        }
        if (r.empty()) r = "module";
        if (std::isdigit((unsigned char)r[0])) r = "_" + r;
        return r;
    }

    // ??from/using ?`Code/window`
    //   - ? / .. ?importRelativeModule
    //   - ?.v / .voxs ?
    //   - '/' ?'.'
    static std::string normalizeModulePath(std::string p){
        if (p.empty() || p[0] == '.') return p;
        auto endsWith = [&](const std::string& suf){
            return p.size() > suf.size() &&
                   p.compare(p.size() - suf.size(), suf.size(), suf) == 0;
        };
        if (endsWith(".voxs")) p = p.substr(0, p.size() - 5);
        else if (endsWith(".v")) p = p.substr(0, p.size() - 2);
        for (char& c : p) if (c == '/') c = '.';
        return p;
    }

    bool voxModuleExists(const std::string& basePath) const {
        if (!findFile(basePath + ".v").empty())    return true;
        if (!findFile(basePath + ".voxs").empty()) return true;
        return !findInitFiles(basePath).empty();
    }

    // ndow.screen / Code.window.screen / A
    std::shared_ptr<NamespaceNode> importNamedModule(std::shared_ptr<ProgramNode> program,
                                                     const std::string& rawPath,
                                                     bool importAll, int line){
        std::vector<std::string> candidates;
        candidates.push_back(rawPath);

        // ??ndow.screen ?Code.window.screen?
        auto dotPos = rawPath.find('.');
        std::string first = (dotPos == std::string::npos) ? rawPath : rawPath.substr(0, dotPos);
        auto aliasIt = _aliasModulePaths.find(first);
        if (aliasIt != _aliasModulePaths.end()){
            candidates.push_back(aliasIt->second + rawPath.substr(first.size()));
        }
        // ode.<path>
        if (rawPath != "Code" && rawPath.rfind("Code.", 0) != 0){
            candidates.push_back("Code." + rawPath);
        }

        for (const auto& cand : candidates){
            std::string basePath = cand;
            std::replace(basePath.begin(), basePath.end(), '.', '/');
            if (!voxModuleExists(basePath)) continue;

            std::string nsName = sanitizeModuleName(cand);
            // ??registerAlias?
            //   `from X using Y` ?Y ?
            //   ???`from GameNode using GameNode` ?
            //   ?GameNode ?vox_mod_GameNode?
            _aliasModulePaths[lastSegment(cand)] = cand;
            _knownNamespaces.insert(nsName);

            auto node = processImport(program, cand, nsName, basePath, importAll, line);
            if (node){
                _importedModules.insert(nsName);
                return node;
            }
            //  C++ ??from ?
            raise(EX_SYNTAX,
                  "'" + rawPath + "' is not a Vox module -'from ... using' needs a .v module",
                  line);
        }
        raise(EX_FILE_NOT_FOUND, "Cannot find module '" + rawPath + "'", line);
    }

    // ?sub / .. / ../.. / ../sub / ../../..
    std::shared_ptr<NamespaceNode> importRelativeModule(std::shared_ptr<ProgramNode> program,
                                                        const std::string& rawPath,
                                                        bool importAll, int line){
        namespace fs = std::filesystem;

        std::size_t i = 0, up = 0;
        while (i < rawPath.size() && rawPath[i] == '.'){
            if (i + 1 < rawPath.size() && rawPath[i + 1] == '.'){
                ++up; i += 2;
            } else {
                ++i;
            }
            if (i < rawPath.size() && rawPath[i] == '/') ++i;
        }
        std::string sub = rawPath.substr(i);

        fs::path dir = fs::path(_baseDir);
        for (std::size_t k = 0; k < up; ++k) dir = dir / "..";
        {
            std::string part;
            std::stringstream ss(sub);
            while (std::getline(ss, part, '/')){
                if (!part.empty()) dir = dir / part;
            }
        }

        std::error_code ec;

        // ?`.sub` b/_init_.v.v?
        //   ?
        fs::path fileMod;
        if (!sub.empty()){
            for (const char* ext : {".v", ".voxs"}){
                fs::path p = dir; p += ext;
                if (fs::exists(p, ec) && fs::is_regular_file(p, ec)){ fileMod = p; break; }
            }
        }

        fs::path canon = fileMod.empty() ? fs::weakly_canonical(dir, ec)
                                         : fs::weakly_canonical(fileMod, ec);
        if (ec) canon = fileMod.empty() ? dir : fileMod;
        std::string canonStr = canon.string();

        std::string baseName = fileMod.empty() ? canon.filename().string()
                                               : canon.stem().string();

        std::string nsName;
        auto nsIt = _relModuleNsByDir.find(canonStr);
        if (nsIt != _relModuleNsByDir.end()){
            nsName = nsIt->second;
        } else {
            std::string candidate = "vox_mod_" + sanitizeIdent(baseName.empty() ? "module" : baseName);
            std::string finalName = candidate;
            int n = 2;
            while (_relModuleNsUsed.count(finalName)) finalName = candidate + "_" + std::to_string(n++);
            _relModuleNsUsed.insert(finalName);
            _relModuleNsByDir[canonStr] = finalName;
            nsName = finalName;
        }

        std::vector<std::string> files;
        if (!fileMod.empty()){
            files.push_back(fileMod.string());
        } else {
            // ?_init_.v / _init_.voxs?<?.v
            for (const char* nm : {"_init_.v", "_init_.voxs"}){
                fs::path p = dir / nm;
                if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) files.push_back(p.string());
            }
            if (files.empty()){
                for (const char* ext : {".v", ".voxs"}){
                    fs::path p = dir / (baseName + ext);
                    if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) files.push_back(p.string());
                }
            }
        }
        if (files.empty()){
            raise(EX_FILE_NOT_FOUND,
                  "Cannot find module '" + rawPath + "' -no " +
                  (baseName.empty() ? std::string("module") : baseName + ".v") +
                  " or _init_.v under '" + dir.string() + "'",
                  line);
        }

        if (!_importedModules.insert(nsName).second){
            auto it = _importedNsNodes.find(nsName);
            return it == _importedNsNodes.end() ? nullptr : it->second;
        }

        // ???
        if (auto reused = reuseNamespaceForFile(files.front(), nsName)){
            if (importAll) reused->importAll = true;
            return reused;
        }

        auto ns = std::make_shared<NamespaceNode>(nsName, importAll);
        program->add(ns);
        for (const auto& f : files) inlineFile(ns, f);
        ns->parentNsPresent = parentNsImported(nsName);
        _importedNsNodes[nsName] = ns;
        return ns;
    }

    void parseFrom(std::shared_ptr<ProgramNode> program){
        collectNewSignatures(program);

        int fromLine = current().line;
        advance(); // from

        // 1) from ?using ?
        std::string rawPath;
        while (!check(TokenType::Using) && !check(TokenType::Semicolon) && !check(TokenType::END)){
            rawPath += advance().value;
        }
        if (rawPath.empty()){
            raise(EX_SYNTAX, "Expected a module path after 'from'", fromLine);
        }
        rawPath = normalizeModulePath(rawPath);
        if (!check(TokenType::Using)){
            raise(EX_SYNTAX, "Expected 'using' after 'from " + rawPath + "'", fromLine);
        }
        eat(TokenType::Using);

        // 2) ? / ?/ ?/ ?
        bool paren = match(TokenType::LParen);
        bool importAll = false;
        std::vector<std::string> names;
        if (match(TokenType::Mul)){
            importAll = true;
        } else {
            if (!check(TokenType::RParen) && !check(TokenType::Semicolon)){
                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX, "Expected a name after 'using'", current().line);
                }
                names.push_back(advance().value);
                while (match(TokenType::Comma)){
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX, "Expected a name after ','", current().line);
                    }
                    names.push_back(advance().value);
                }
            }
        }
        if (paren) eat(TokenType::RParen);
        eat(TokenType::Semicolon);
        if (!importAll && names.empty()){
            raise(EX_SYNTAX, "Expected at least one name in 'from ... using ...'", fromLine);
        }

        // 3) ?
        std::shared_ptr<NamespaceNode> nsNode;
        if (rawPath[0] == '.'){
            nsNode = importRelativeModule(program, rawPath, importAll, fromLine);
        } else {
            nsNode = importNamedModule(program, rawPath, importAll, fromLine);
        }
        if (!nsNode){
            raise(EX_FILE_NOT_FOUND, "Cannot import module '" + rawPath + "'", fromLine);
        }

        // 4) ?
        if (importAll){
            _importAllNs.insert(nsNode->name);
            nsNode->importAll = true;
            return;
        }

        for (const auto& n : names){
            bool exists = false;
            for (const auto& s : nsNode->statements){
                if (std::dynamic_pointer_cast<NamespaceNode>(s)) continue;
                for (const auto& en : s->publicExportedNames()){
                    if (en == n){ exists = true; break; }
                }
                if (exists) break;
            }
            if (!exists){
                auto mit = _namespaceMembers.find(nsNode->name);
                if (mit != _namespaceMembers.end() && mit->second.count(n)) exists = true;
            }
            if (!exists){
                raise(EX_NAME,
                      "module '" + rawPath + "' has no public symbol '" + n + "'",
                      fromLine);
            }
            auto& owners = _fromImportedNames[n];
            if (!owners.empty() && owners.count(nsNode->name) == 0){
                raise(EX_NAME,
                      "name '" + n + "' is already imported from another module; "
                      "rename one of them or use the qualified form",
                      fromLine);
            }
            owners.insert(nsNode->name);
            if (std::find(nsNode->importNames.begin(), nsNode->importNames.end(), n)
                == nsNode->importNames.end()){
                nsNode->importNames.push_back(n);
            }
        }
    }

    // ?7 `from X using name` 7?ns ?
    bool isFromImportedName(const std::string& name, const std::string& ns) const {
        auto it = _fromImportedNames.find(name);
        if (it == _fromImportedNames.end()) return false;
        if (it->second.count(ns) > 0) return true;
        // ?
        for (const auto& owner : it->second){
            auto a = _nsAlias.find(owner);
            if (a != _nsAlias.end() && a->second == ns) return true;
            auto af = _nsFile.find(owner);
            auto bf = _nsFile.find(ns);
            if (af != _nsFile.end() && bf != _nsFile.end() && af->second == bf->second) return true;
        }
        return false;
    }
    bool isFromImportedName(const std::string& name) const {
        return _fromImportedNames.count(name) > 0;
    }
    // ?ox_mod_Code_window ?vox_mod_Code?
    bool parentNsImported(const std::string& ns) const {
        auto pos = ns.rfind('_');
        if (pos == std::string::npos || pos <= 8) return true;
        return _importedModules.count(ns.substr(0, pos)) > 0;
    }

    // ?AST ?ClassNode ?_knownClasses
    void registerClassesRecursive(const AstNodePtr& node,
                                  const std::string& nsPrefix = "",
                                  bool includePrivate = true){
        if (!node) return;
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (!includePrivate && cls->isPrivate) return;
            _knownClasses.insert(cls->name);
            if (!nsPrefix.empty()){
                _classToNamespace[cls->name].insert(nsPrefix);
            }
            return;
        }
        // ??
        if (auto en = std::dynamic_pointer_cast<EnumNode>(node)){
            if (!includePrivate && _privateClasses.count(en->name)) return;
            _knownEnums.insert(en->name);
            if (!nsPrefix.empty()){
                _classToNamespace[en->name].insert(nsPrefix);
            }
            return;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            if (!includePrivate && ns->isPrivate) return;
            // ?using ?
            // ?`window.vox_mod_Code`?
            std::string newPrefix;
            if (ns->name.rfind("vox_mod_", 0) == 0) {
                newPrefix = ns->name;
            } else {
                newPrefix = nsPrefix.empty()
                          ? ns->name
                          : (nsPrefix + "::" + ns->name);
            }
            for (const auto& s : ns->statements)
                registerClassesRecursive(s, newPrefix, includePrivate);
            return;
        }
        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements)
                registerClassesRecursive(s, nsPrefix, includePrivate);
            return;
        }
    }

    // ??+ ?
    void collectMembers(const AstNodePtr& node, const std::string& nsName){
        if (!node) return;
        const bool hidePrivate = _moduleKey.empty();

        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (hidePrivate && cls->isPrivate) return;
            if (cls->isAppend) return;   // ?append ?
            std::set<std::string> ms;
            std::set<std::string> ifs;
            std::map<std::string, std::string> ftypes;
            std::map<std::string, VarAccessBinding> faccessors;
            // ?amespace ?
            std::string clsKey = nsName.empty()
                               ? cls->name
                               : (nsName + "::" + cls->name);
            for (const auto& f : cls->fields){
                ms.insert(f.name);
                faccessors[f.name] = VarAccessBinding{f.accessor, cls->name, true, f.isStatic};
                if (!f.isStatic){
                    ifs.insert(f.name);
                    ftypes[f.name] = f.isReactive ? ("Reactive<" + f.typeName + ">") : f.typeName;
                    // ??weak ?MemberAccessNode::toC ?lock
                    if (vox_is_weak_type(f.typeName)){
                        vox_register_weak_field(clsKey,    f.name);
                        vox_register_weak_field(cls->name, f.name);
                    }
                }
            }
            // ??
            for (const auto& sig : cls->signals){
                ms.insert(sig.name);
                ifs.insert(sig.name);   // ?self.collision ???
            }
            for (const auto& m : cls->methods){
                ms.insert(m.name);
                if (m.isCtor) ms.insert("_init_");
                if (m.isDtor) ms.insert("_del_");
                if (m.access == "private" && !m.isCtor && !m.isDtor){
                    _classPrivateMethods[cls->name].insert(m.name);
                }
                if (m.isConst){
                    _classConstMethods[cls->name].insert(m.name);
                }
                if (m.name == "_new_" && m.params.size() == 1) {
                    std::string fullKey = nsName.empty() ? cls->name : (nsName + "::" + cls->name);
                    _classNewTargetType[fullKey].push_back(m.params[0].type);
                    _classNewTargetType[cls->name].push_back(m.params[0].type);
                }
            }
            ms.insert("vox_type_name");
            ms.insert("vox_is_type");
            if (cls->isStruct) ms.insert("toString");
            if (cls->isStruct) _structNames.insert(cls->name);
            
            std::set<std::string> publics;
            for (const auto& f : cls->fields){
                if (f.access == "public") publics.insert(f.name);
            }
            for (const auto& m : cls->methods){
                if (m.access == "public") publics.insert(m.name);
            }
            _classPublicMembers[cls->name] = publics;

            _classMembers[cls->name] = ms;
            // ?`_del_` ?+ ?shared_ptr<T>?
            //   ?
            //   ?List/?
            if (ms.count("_del_")) {
                vox_shared_types().insert(cls->name);
            }
            {
                bool hasInit = false, hasNew = false;
                for (const auto& m : cls->methods) {
                    if (m.isCtor) hasInit = true;
                    if (m.name == "_new_") hasNew = true;
                }
                if (hasInit && !hasNew && vox_shared_types().count(cls->name))
                    vox_shared_deferred_init_types().insert(cls->name);
            }
            _classInstanceFields[cls->name] = ifs;
            _classFieldTypes[cls->name] = std::move(ftypes);
            _classFieldAccessors[cls->name] = std::move(faccessors);
            return;
        }
        
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            // ??nsName ?keyame ?
            std::string curKey = nsName.empty() ? ns->name : nsName;
            if (hidePrivate && ns->isPrivate) return;
            std::set<std::string> ms;
            for (const auto& s : ns->statements){
                if (auto f = std::dynamic_pointer_cast<FunctionDeclNode>(s)){
                    if (hidePrivate && f->isPrivate) continue;
                    ms.insert(f->name);
                } else if (auto c = std::dynamic_pointer_cast<ClassNode>(s)){
                    if (hidePrivate && c->isPrivate) continue;
                    ms.insert(c->name);
                    collectMembers(s, curKey);
                } else if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(s)){
                    if (hidePrivate && v->isPrivate) continue;
                    for (const auto& n : v->names){
                        ms.insert(n);
                        _namespaceVars[curKey][n] = v->typeName;
                    }
                } else if (auto e = std::dynamic_pointer_cast<EnumNode>(s)){
                    if (hidePrivate && _privateClasses.count(e->name)) continue;
                    ms.insert(e->name);
                } else if (auto sig = std::dynamic_pointer_cast<SignalDeclNode>(s)){
                    ms.insert(sig->name);
                } else if (auto eb = std::dynamic_pointer_cast<ExternBlockNode>(s)){
                    for (const auto& d : eb->decls){
                        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(d)){
                            ms.insert(fn->name);
                        }
                    }
                } else if (auto sub = std::dynamic_pointer_cast<NamespaceNode>(s)){
                    ms.insert(sub->name);
                    collectMembers(s, curKey + "::" + sub->name);      // ?curKey ?
                }
            }
            _namespaceMembers[curKey] = ms;
            return;
        }

        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements){
                collectMembers(s, nsName);
            }
            return;
        }
    }

    // ?.v/.voxs 17?NamespaceNode ?
    void inlineFile(const std::shared_ptr<NamespaceNode>& ns, const std::string& filePath){
        namespace fs = std::filesystem;
        std::error_code canonEc;
        std::string canonPath = fs::weakly_canonical(filePath, canonEc).string();
        if (canonEc) canonPath = filePath;

        // ???ameNode / Lib.gameNode?
        //   ?"ambiguous"?
        _nsFile[ns->name] = canonPath;
        _fileNs[canonPath] = ns->name;
        ns->sourceFile = filePath;

        std::string content = readFile(filePath);
        if (content.empty()) return;

        Lexer subLexer(content, filePath);
        auto subTokens = subLexer.tokenize();

        std::string subBase = fs::path(filePath).parent_path().string();

        Parser subParser(subTokens, content, filePath, subBase, &_importedModules, _searchDirs);

        // ??Parser ?Parser ?
        //   13?pathlib ?Code._init_.v ?File ?
        subParser._knownClasses       = _knownClasses;
        subParser._knownInterfaces    = _knownInterfaces;
        subParser._knownEnums         = _knownEnums;
        subParser._knownEnumMembers   = _knownEnumMembers;   // ??
        subParser._knownExceptions    = _knownExceptions;
        subParser._knownNamespaces    = _knownNamespaces;
        subParser._classToNamespace   = _classToNamespace;
        subParser._classBaseMap       = _classBaseMap;
        subParser._classBaseLists     = _classBaseLists;
        subParser._namespaceAliases   = _namespaceAliases;
        subParser._typeAliases        = _typeAliases;
        subParser._hiddenTypeNames    = _hiddenTypeNames;
        subParser._voxFunctionNames   = _voxFunctionNames;
        subParser._functionSignatures = _functionSignatures;
        subParser._genericFunctions   = _genericFunctions;   // ??Parser ?
        subParser._globalVarNames     = _globalVarNames;
        subParser._parseVarTypes      = _parseVarTypes;        // ?
        // ??const/?
        subParser._moduleVarOwners    = _moduleVarOwners;
        subParser._moduleKey          = ns->name;
        subParser._signalSignatures = _signalSignatures;
        subParser._canAppendClasses   = _canAppendClasses;
        subParser._classPublicMembers = _classPublicMembers;
        subParser._appendMethods      = _appendMethods;

        // ??
        subParser._fileNs              = _fileNs;
        subParser._nsFile              = _nsFile;
        subParser._nsAlias             = _nsAlias;

        // ??`from Code.window using ...`?Parser ?
        //   processImport ?Parser 
        //   ?"'Code.window' is not a Vox module"?
        subParser._importedNsNodes    = _importedNsNodes;

        subParser._importAllNs.clear();   // ??subParser ?.* ?

        // ??
        subParser.isWarning     = isWarning;
        subParser.mutedWarnings = mutedWarnings;
        subParser.keepGoing     = keepGoing;          // ?

        auto subProgram = std::dynamic_pointer_cast<ProgramNode>(subParser.parse());

        // ??
        //   ?`canvas.getHandle()` ?optional ?
        //   ?C++ ?"'std::optional<...>' has no member named '...'"?
        //    subProgram->statements ?
        if (subProgram) {
            markModuleFunctions(subProgram);
            // ?/peCheckProgram ?
            //   random.Random / pathlib.Path ?
            //   ?Parser ?
            subParser.registerClassesRecursive(subProgram, ns->name);
            subParser.typeCheckProgram(subProgram);
            ns->alreadyTypeChecked = true;
            // ?warning ??
            // 171?type-check ?namespace?warning ?
            // ?
            for (std::size_t wi = 0; wi < subParser.warnings().size(); ++wi) {
                const std::string& w = subParser.warnings()[wi];
                // ?unused ?
                if (w.find("Lib/Code") != std::string::npos ||
                    w.find("Lib\\Code") != std::string::npos) continue;
                _warnings.push_back(w);
                if (wi < subParser.warningLocs().size()) _warnLocs.push_back(subParser.warningLocs()[wi]);
            }
        }

        // ?S?Parser
        for (const auto& e : subParser._errors){
            _errors.push_back(e);
        }

        // ??subParser ?.* ?ns ?using namespace
        for (const auto& u : subParser._importAllNs){
            ns->internalUsings.push_back(u);
        }
        // ??`from X using a;` ??using X::a;
        for (const auto& kv : subParser._fromImportedNames){
            for (const auto& un : kv.second){
                bool dup = false;
                for (const auto& e : ns->internalUsingNames){
                    if (e.first == un && e.second == kv.first){ dup = true; break; }
                }
                if (!dup) ns->internalUsingNames.push_back({un, kv.first});
            }
        }
        // ??Parser ?
        _genericFunctions.insert(subParser._genericFunctions.begin(),
                                subParser._genericFunctions.end());

        if (subProgram){
            // ?Parser ?Parser ?_knownClasses
            registerClassesRecursive(subProgram, ns->name, false);

            for (auto& stmt : subProgram->statements){
                if (std::dynamic_pointer_cast<EndNode>(stmt)) continue;

                if (auto subNs = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                    // ?importAll ?NamespaceNode ???
                    //   `using namespace X;` ?*?*?
                    //   ?X ?
                    if (_topLevelProgram && !subNs->importAll){
                        _topLevelProgram->add(subNs);
                        _importedNsNodes[subNs->name] = subNs;
                    } else {
                        ns->add(stmt);
                    }
                } else if (auto subEx = std::dynamic_pointer_cast<ExternBlockNode>(stmt)){
                    if (_topLevelProgram){
                        _topLevelProgram->add(subEx);
                    } else {
                        ns->add(stmt);
                    }
                } else {
                    // 1621?namespace?
                    // E17117111?
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)) {
                        var->isGlobal = false;
                    }

                    ns->add(stmt);
                }
            }
        }
        _importedModules.insert(subParser.importedModules().begin(), subParser.importedModules().end());
        for (const auto& kv : subParser._fileNs) _fileNs.insert(kv);
        for (const auto& kv : subParser._nsFile) _nsFile.insert(kv);
        for (const auto& kv : subParser._nsAlias) _nsAlias.insert(kv);
        for (const auto& kv : subParser._classBaseMap) _classBaseMap.insert(kv);
        for (const auto& kv : subParser._classBaseLists) {
            auto& dst = _classBaseLists[kv.first];
            for (const auto& b : kv.second)
                if (std::find(dst.begin(), dst.end(), b) == dst.end()) dst.push_back(b);
        }
        // ?I18N[lang] ?any?
        // ?g++ ?no matching function?
        for (const auto& kv : subParser._parseVarTypes) _parseVarTypes.insert(kv);

        auto privateShort = [](const std::string& key) {
            std::string s = key;
            auto p = s.rfind("::");
            if (p != std::string::npos) s = s.substr(p + 2);
            auto d = s.rfind('.');
            if (d != std::string::npos) s = s.substr(d + 1);
            return s;
        };
        auto isPrivateClass = [&](const std::string& key) {
            return subParser._privateClasses.count(privateShort(key)) > 0;
        };
        auto isPrivateFunc = [&](const std::string& key) {
            return subParser._privateFunctions.count(privateShort(key)) > 0;
        };
        auto isPrivateGlobal = [&](const std::string& key) {
            return subParser._privateGlobals.count(privateShort(key)) > 0;
        };
        auto isPrivateNamespace = [&](const std::string& key) {
            return subParser._privateNamespaces.count(privateShort(key)) > 0;
        };

        // ??subParser ???`using` ?
        //   ?collectSignatures?
        for (const auto& kv : subParser._functionSignatures){
            if (isPrivateFunc(kv.first)) continue;
            std::string key = kv.first;

            if (key.find("::") == std::string::npos &&
                key.find('.') == std::string::npos){
                key = ns->name + "::" + key;
            }

            auto& dst = _functionSignatures[key];

            for (const auto& sig : kv.second){
                bool duplicate = false;

                for (const auto& existing : dst){
                    if (sameSignature(existing, sig)){
                        duplicate = true;
                        break;
                    }
                }

                if (!duplicate){
                    dst.push_back(sig);
                }
            }
        }

        // ??Parser ?
        for (const auto& kv : subParser._functionReturnTypes){
            if (isPrivateFunc(kv.first)) continue;
            std::string key = kv.first;

            if (key.find("::") == std::string::npos &&
                key.find('.') == std::string::npos){
                key = ns->name + "::" + key;
            }

            if (!_functionReturnTypes.count(key)){
                _functionReturnTypes[key] = kv.second;
            }
        }
        // ???A?17?
        for (const auto& name : subParser._definedFunctionNames){
            if (isPrivateFunc(name)) continue;
            _definedFunctionNames.insert(name);
        }
        for (const auto& kv : subParser._declaredOnlyFunctionNames){
            if (isPrivateFunc(kv.first)) continue;
            if (!_declaredOnlyFunctionNames.count(kv.first)){
                _declaredOnlyFunctionNames[kv.first] = kv.second;
            }
        }
        // ??Vox ?
        //   ?_functionSignatures ?
        //   ?_voxFunctionNames gnal ?
        //   ?
        for (const auto& name : subParser._voxFunctionNames){
            if (isPrivateFunc(name)) continue;
            _voxFunctionNames.insert(name);
        }
        // ??
        for (const auto& kv : subParser._moduleVarOwners){
            if (isPrivateGlobal(kv.first)) continue;
            auto& dst = _moduleVarOwners[kv.first];
            dst.insert(kv.second.begin(), kv.second.end());
        }
        
        // ?signal ?function signature ?
        for (const auto& kv : subParser._signalSignatures){
            _signalSignatures.insert(kv);
        }
        for (const auto& c : subParser._knownClasses)        if (!isPrivateClass(c)) _knownClasses.insert(c);
        for (const auto& s : subParser._structNames)         if (!isPrivateClass(s)) _structNames.insert(s);
        // ????
        //   dd_ / _mul_ / ...?
        for (const auto& kv : subParser._classMembers){
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classMembers[kv.first];
            dst.insert(kv.second.begin(), kv.second.end());
        }
        // ?ferTypeExpr ?self.x / ?
        for (const auto& kv : subParser._classFieldTypes){
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classFieldTypes[kv.first];
            for (const auto& f : kv.second){
                if (!dst.count(f.first)) dst[f.first] = f.second;
            }
        }
        for (const auto& kv : subParser._classFieldAccessors){
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classFieldAccessors[kv.first];
            for (const auto& f : kv.second){
                if (!dst.count(f.first)) dst[f.first] = f.second;
            }
        }
        for (const auto& c : subParser._knownInterfaces)     if (!isPrivateClass(c)) _knownInterfaces.insert(c);
        for (const auto& c : subParser._knownEnums)          if (!isPrivateClass(c)) _knownEnums.insert(c);
        for (const auto& kv : subParser._knownEnumMembers)   if (!isPrivateClass(kv.first)) _knownEnumMembers.insert(kv);
        for (const auto& c : subParser._knownExceptions)     if (!isPrivateClass(c)) _knownExceptions.insert(c);
        for (const auto& c : subParser._knownNamespaces)     if (!isPrivateNamespace(c)) _knownNamespaces.insert(c);
        for (const auto& c : subParser._externFunctions)     _externFunctions.insert(c);
        for (const auto& kv : subParser._classToNamespace){
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classToNamespace[kv.first];
            for (const auto& ns : kv.second) dst.insert(ns);
        }
        // ??
        for (const auto& kv : subParser._namespaceAliases){
            if (isPrivateNamespace(kv.first)) continue;
            auto it = _namespaceAliases.find(kv.first);
            if (it == _namespaceAliases.end()){
                // ?Parser ???
                _namespaceAliases[kv.first] = kv.second;
            }
            // ?Parser ?
            // ???
        }
        // ??
        for (const auto& kv : subParser._ambiguousAliases){
            for (const auto& cand : kv.second){
                _ambiguousAliases[kv.first].insert(cand);
            }
        }
        for (const auto& kv : subParser._classNewTargetType) {
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classNewTargetType[kv.first];
            for (const auto& targetType : kv.second) {
                if (std::find(dst.begin(), dst.end(), targetType) == dst.end()) {
                    dst.push_back(targetType);
                }
            }
        }
        // ?CanAppend / Append 1?
        for (const auto& kv : subParser._canAppendClasses){
            if (!isPrivateClass(kv.first)) _canAppendClasses.insert(kv);
        }
        for (const auto& kv : subParser._declaredClasses){
            if (!isPrivateClass(kv.first)) _declaredClasses.insert(kv);
        }
        for (const auto& kv : subParser._classPublicMembers){
            if (!isPrivateClass(kv.first)) _classPublicMembers.insert(kv);
        }
        for (const auto& kv : subParser._appendMethods){
            for (const auto& m : kv.second){
                auto& dst = _appendMethods[kv.first][m.first];
                for (const auto& sig : m.second){
                    dst.push_back(sig);
                }
            }
        }
    }

    void markModuleFunctions(const AstNodePtr& node){
        if (!node) return;
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            fn->isModuleInline = true;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& s : ns->statements) markModuleFunctions(s);
            return;
        }
        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements) markModuleFunctions(s);
        }
    }

    std::shared_ptr<NamespaceNode> processImport(std::shared_ptr<ProgramNode> program,
                       const std::string& moduleName,
                       const std::string& nsName,
                       const std::string& basePath,
                       bool importAll,
                       int usingLine){
        
        if (!_importedModules.insert(nsName).second){
            // ??placeholder
            //   placeholder ?`namespace X {}`?X
            //   `using namespace X;` ?parseUsing ?_importAllNs ?
            //   inlineFile ?internalUsings
            auto it = _importedNsNodes.find(nsName);
            if (it != _importedNsNodes.end()) return it->second;
            // ??
            for (const auto& stmt : program->statements){
                if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                    if (ns->name == nsName){
                        _importedNsNodes[nsName] = ns;
                        return ns;
                    }
                }
            }
            return nullptr;
        }

        namespace fs = std::filesystem;
        static const std::vector<std::string> extensions = {
            ".v", ".voxs", ".h", ".hpp", ".c", ".cpp"
        };
        bool found = false;

        // 1) ?base>/<basePath><ext>
        for (const auto& ext : extensions){
            std::string candidate = findFile(basePath + ext);      // ??
            if (!candidate.empty()){
                found = true;
                bool local = (ext == ".v" || ext == ".voxs");
                if (local){
                    if (auto reused = reuseNamespaceForFile(candidate, nsName)){
                        if (importAll) reused->importAll = true;
                        return reused;
                    }
                    auto ns = std::make_shared<NamespaceNode>(nsName, importAll);
                    program->add(ns);                // ??
                    inlineFile(ns, candidate);        // ??inline subNs ?
                    ns->parentNsPresent = parentNsImported(nsName);
                    _importedNsNodes[nsName] = ns;
                    return ns;
                } else {
                    program->add(std::make_shared<ImportNode>(moduleName, candidate, false, importAll));
                    return nullptr;
                }
            }
        }

        // 2) ?_init_.v / _init_.voxs
        if (!found){
            auto inits = findInitFiles(basePath);
            if (!inits.empty()){
                if (auto reused = reuseNamespaceForFile(inits.front(), nsName)){
                    if (importAll) reused->importAll = true;
                    return reused;
                }
                auto ns = std::make_shared<NamespaceNode>(nsName, importAll);
                program->add(ns);                 // ??
                for (const auto& f : inits){
                    inlineFile(ns, f);            // ??inline
                }
                ns->parentNsPresent = parentNsImported(nsName);
                _importedNsNodes[nsName] = ns;
                found = true;
                return ns;
            }
        }

        if (!found){
            raise(EX_FILE_NOT_FOUND, "Cannot find module '" + moduleName + "'", usingLine);
        }
        return nullptr;
    }

    static std::string readFile(const std::string& path){
        std::ifstream file(path, std::ios::in | std::ios::binary);
        if (!file.is_open()) return "";
        std::ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    }

    // ---------------- namespace ----------------
    AstNodePtr parseNamespace(const std::string& parentPrefix = ""){
        int ln = current().line;
        bool isPriv = takePrivateFlag();
        advance(); // namespace
        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected namespace name", ln);
        }
        Token nameTok = advance();
        std::string name = nameTok.value;

        // ??
        if (name == "vox"){
            throw CompileError(EX_NAME,
                "'vox' is a reserved name -it is the Vox runtime root namespace "
                "and already holds String / Any / List / Exception / ...\n"
                "  (hint: pick a different namespace name, e.g. '" +
                name + "_" + std::to_string(nameTok.line) + "' or any non-reserved identifier)",
                _fileName, getLine(nameTok.line), nameTok.line,
                nameTok.col, (int)name.size(), "reserved name");
        }
        if (name == "std"){
            throw CompileError(EX_NAME,
                "'std' is the C++ standard library namespace and must not be user-declared",
                _fileName, getLine(nameTok.line), nameTok.line,
                nameTok.col, (int)name.size(), "reserved name");
        }
        if (name.compare(0, 8, "vox_mod_") == 0){
            throw CompileError(EX_NAME,
                "'vox_mod_*' is the internal module-system prefix and must not be user-declared",
                _fileName, getLine(nameTok.line), nameTok.line,
                nameTok.col, (int)name.size(), "reserved prefix");
        }

        // ??
        std::string fullName = parentPrefix.empty()
                            ? name
                            : (parentPrefix + "::" + name);

        eat(TokenType::LBrace);
        auto ns = std::make_shared<NamespaceNode>(name, false);
        ns->isPrivate = isPriv;
        if (isPriv) _privateNamespaces.insert(name);
        if (isPriv) _privateNsDepth++;
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            if (check(TokenType::KwPrivate)){
                advance();
                _nextDeclPrivate = true;
                continue;
            }
            if (check(TokenType::KwPublic)){
                advance();
                _nextDeclPrivate = false;
                continue;
            }
            if (check(TokenType::KwClass)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass(false, false, false, fullName));
                ns->add(cls);
            } else if (check(TokenType::KwNamespace)){
                ns->add(parseNamespace(fullName));         // ??
            } else if (check(TokenType::KwExtern)){
                ns->add(parseExtern());
            } else if (check(TokenType::KwSignal)){
                ns->add(parseSignal(fullName + "::"));   // ??namespace ?
            } else if (startsDeclaration()){
                bool isConst = match(TokenType::KwConst);
                std::string tn = parseTypeName();
                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX, "Expected name", current().line);
                }
                Token nTok = advance();
                if (check(TokenType::LParen)){
                    ns->add(parseFunctionDeclaration(tn, nTok.value));
                } else {
                    std::vector<std::string> names { nTok.value };
                    std::vector<AstNodePtr> values;
                    if (match(TokenType::Equal)) values.push_back(voxWrapOpt(parseExpression(), tn));
                    else values.push_back(defaultValue(tn));
                    while (match(TokenType::Comma)){
                        Token n = advance();
                        names.push_back(n.value);
                        if (match(TokenType::Equal)) values.push_back(voxWrapOpt(parseExpression(), tn));
                        else values.push_back(defaultValue(tn));
                    }
                    eat(TokenType::Semicolon);
                    ns->add(std::make_shared<VariableDeclNode>(tn, names, values, isConst, nTok.line));
                }
            } else {
                raise(EX_SYNTAX, "Expected declaration in namespace", current().line);
            }
        }
        eat(TokenType::RBrace);

        // ??s2.y ? ?s.s2.y ?
        _knownNamespaces.insert(name);
        _knownNamespaces.insert(fullName);
        collectMembers(ns, fullName);      // ??

        // ??namespace ???_classToNamespace?
        //   ?A.foo() 17?s::A::foo?typeCheck 17?
        //   ?A ??namespace ??
        //   ?parentPrefix ?fullName ?registerClassesRecursive
        //   ?NamespaceNode ?ns->name?
        if (isPriv) _privateNsDepth--;
        registerClassesRecursive(ns, parentPrefix);

        return ns;
    }

    // ========== ?lambda ?==========

    static bool stmtAlwaysReturns(const AstNodePtr& node);
    static bool blockAlwaysReturns(const std::shared_ptr<BlockNode>& blk);

    // ?/ lambda / ?
    void checkReturnStatements(const AstNodePtr& node){
        if (!node) return;

        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            bool hasReturn = blockAlwaysReturns(lam->body);
            
            // ??any?return?void ?
            if (lam->returnType == "any" && !hasReturn) {
                lam->returnType = "void";
            }

            if (lam->returnType != "void" && !hasReturn){
                std::string lineStr = getLine(lam->line);
                int col = (int)lineStr.find(lam->returnType);
                if (col < 0) col = 0;
                throw CompileError(EX_TYPE,
                      "lambda declared to return '" + lam->returnType
                      + "' must return a value",
                      _fileName, lineStr, lam->line, col, (int)lam->returnType.size(), "must return a value");
            }
        }
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            // ??Task<T> ?
            //   async void foo() ?returnType = "asyncio.Task<void>" ?innerRet = "void"
            //   async int  foo() ?returnType = "asyncio.Task<int>"  ?innerRet = "int"
            std::string innerRet = fn->returnType;
            if (innerRet.rfind("asyncio.Task<", 0) == 0 && innerRet.back() == '>'){
                innerRet = innerRet.substr(13, innerRet.size() - 14);
            } else if (innerRet.rfind("Task<", 0) == 0 && innerRet.back() == '>'){
                innerRet = innerRet.substr(5, innerRet.size() - 6);
            }

            // extern / ???
            if (!fn->isExtern
                && fn->body != nullptr
                && innerRet != "void"           // ??
                && !blockAlwaysReturns(fn->body)){
                std::string lineStr = getLine(fn->line);
                int col = (int)lineStr.find(fn->name);
                if (col < 0) col = 0;
                throw CompileError(EX_TYPE,
                      "function '" + fn->name + "' declared to return '"
                      + fn->returnType + "' must return a value",
                      _fileName, lineStr, fn->line, col, (int)fn->name.size(), "must return a value");
            }
        }
        if (auto nf = std::dynamic_pointer_cast<NestedFunctionNode>(node)){
            if (nf->returnType != "void"
                && !blockAlwaysReturns(nf->body)){
                // NestedFunctionNode ?
                throwAtLine(EX_TYPE,
                      "nested function '" + nf->name
                      + "' declared to return '" + nf->returnType
                      + "' must return a value (^~^)",
                      1);
            }
        }
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (!cls->isInterface){
                for (const auto& m : cls->methods){
                    if (m.isCtor) continue;
                    if (m.returnType.empty()) continue;

                    // ??Task<T>
                    std::string innerRet = m.returnType;
                    if (innerRet.rfind("asyncio.Task<", 0) == 0 && innerRet.back() == '>'){
                        innerRet = innerRet.substr(13, innerRet.size() - 14);
                    } else if (innerRet.rfind("Task<", 0) == 0 && innerRet.back() == '>'){
                        innerRet = innerRet.substr(5, innerRet.size() - 6);
                    }

                    if (innerRet == "void") continue;
                    if (!m.hasBody) continue;
                    if (!m.body) continue;
                    if (!blockAlwaysReturns(m.body)){
                        std::string lineStr = getLine(m.line);
                        int col = (int)lineStr.find(m.name);
                        if (col < 0) col = 0;
                        throw CompileError(EX_TYPE,
                              "method '" + cls->name + "." + m.name
                              + "' declared to return '" + m.returnType
                              + "' must return a value",
                              _fileName, lineStr, m.line, col, (int)m.name.size(), "must return a value");
                    }
                }
            }
        }

        // ?
        for (const auto& c : getChildren(node)){
            checkReturnStatements(c);
        }
    }

    // ========== ?==========

    void checkTopLevelVarDuplicates(const std::shared_ptr<ProgramNode>& program){
        std::set<std::string> seen;
        for (const auto& stmt : program->statements){
            if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                for (const auto& n : var->names){
                    if (!seen.insert(n).second){
                        throwAtLine(EX_NAME,
                              "top-level variable '" + n
                              + "' is already declared",
                              var->line);
                    }
                }
            }
        }
    }

    // ??class ?
    void checkTopLevelClassDuplicates(const std::shared_ptr<ProgramNode>& program){
        std::map<std::string, int> seen;   // ???
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (cls->isAppend) continue;   // ?Append ?
                auto it = seen.find(cls->name);
                if (it != seen.end()){
                    throwAtLine(EX_NAME,
                        "class '" + cls->name + "' is already declared (first at line "
                        + std::to_string(it->second) + ")",
                        cls->line);
                }
                seen[cls->name] = cls->line;
            }
        }
    }

    // ??
    void checkFunctionOverloadDuplicates(const std::shared_ptr<ProgramNode>& program){
        // ??1??1?
        std::map<std::string, std::map<std::string, int>> seen;
        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;           // extern ?
                if (!fn->body) continue;              // ?
                if (!fn->templateParams.empty()) continue;   // ?

                // ?int,string,List<int>"
                std::string sig;
                for (std::size_t i = 0; i < fn->params.size(); ++i){
                    if (i > 0) sig += ",";
                    sig += fn->params[i].type;
                }

                auto& perName = seen[fn->name];
                auto it = perName.find(sig);
                if (it != perName.end()){
                    throwAtLine(EX_NAME,
                        "function '" + fn->name + "' with signature (" + sig
                        + ") is already defined (first at line "
                        + std::to_string(it->second) + ")",
                        fn->line);
                }
                perName[sig] = fn->line;
            }
        }
    }

    // ????Vox ?extern?
    //   ?`void func(); func();` ?C++ ?undefined reference
    void checkUndeclaredFunctionCalls(const std::shared_ptr<ProgramNode>& program){
        // ?declaredOnly ?
        for (const auto& name : _definedFunctionNames){
            _declaredOnlyFunctionNames.erase(name);
        }
        if (_declaredOnlyFunctionNames.empty()) return;

        // ???
        std::map<std::string, int> firstCallLine;
        std::function<void(const AstNodePtr&)> walk = [&](const AstNodePtr& node){
            if (!node) return;
            if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
                if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                    const std::string& nm = v->name;
                    if (_declaredOnlyFunctionNames.count(nm) > 0
                        && _externFunctions.count(nm) == 0
                        && firstCallLine.find(nm) == firstCallLine.end()){
                        firstCallLine[nm] = call->line;
                    }
                }
            }
            for (const auto& c : getChildren(node)) walk(c);
        };
        for (const auto& stmt : program->statements) walk(stmt);

        // ?error??? body"?
        for (const auto& kv : firstCallLine){
            const std::string& nm  = kv.first;
            const int callLine     = kv.second;

            auto it = _declaredOnlyFunctionNames.find(nm);
            const int declLine = (it != _declaredOnlyFunctionNames.end())
                               ? it->second : 0;

            std::string msg =
                "function '" + nm + "' is declared but never defined\n"
                "  declared at line " + std::to_string(declLine > 0 ? declLine : callLine)
                + ", first called at line " + std::to_string(callLine) + "\n"
                "  (hint: add a body '{ ... }', remove the call, "
                "or mark it 'extern' if it's implemented in C++)";

            throw CompileError(EX_NAME, msg,
                _fileName, getLine(callLine), callLine,
                inferCol(callLine, nm), (int)nm.size(),
                "undefined function");
        }
    }

    // ???
    void warnUnusedDeclarations(const std::shared_ptr<ProgramNode>& program){
        if (_declaredOnlyFunctionNames.empty()) return;
        
        // ?AST 
        std::set<std::string> called;
        std::function<void(const AstNodePtr&)> walk = [&](const AstNodePtr& node){
            if (!node) return;
            if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
                if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                    called.insert(v->name);
                }
            }
            for (const auto& c : getChildren(node)) walk(c);
        };
        for (const auto& stmt : program->statements) walk(stmt);
        
        // A1??117?
        for (const auto& kv : _declaredOnlyFunctionNames){
            const std::string& name = kv.first;
            int line = kv.second;
            if (_definedFunctionNames.count(name) > 0) continue;
            if (_externFunctions.count(name) > 0) continue;
            if (called.count(name) > 0) continue;
            warn(line,
                 "function '" + name +
                 "' is declared but never used or defined -- "
                 "add a body or remove the declaration",
                 inferCol(line, name),
                 static_cast<int>(name.size()));
        }
    }

    // ---------------- extern ----------------
    AstNodePtr parseExtern(){
        int ln = current().line;
        advance(); // extern
        auto block = std::make_shared<ExternBlockNode>();
        if (match(TokenType::LBrace)){
            while (!check(TokenType::RBrace) && !check(TokenType::END)){
                // ??template ?
                std::vector<std::string> tmplParams;
                if (check(TokenType::KwTemplate)){
                    tmplParams = parseTemplatePrefix();
                }

                std::string tn = parseTypeName();
                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX, "Expected function name in extern block", current().line);
                }
                Token nTok = advance();
                auto params = parseParamList();
                eat(TokenType::Semicolon);
                auto fn = std::make_shared<FunctionDeclNode>(
                    tn, nTok.value, params, nullptr, true);
                fn->templateParams = std::move(tmplParams);
                block->add(fn);
            }
            eat(TokenType::RBrace);
        } else {
            std::string tn = parseTypeName();
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected function name after 'extern'", ln);
            }
            Token nTok = advance();
            auto params = parseParamList();
            eat(TokenType::Semicolon);
            block->add(std::make_shared<FunctionDeclNode>(
                tn, nTok.value, params, nullptr, true));
        }
        return block;
    }

    // ---------------- raise ----------------
    AstNodePtr parseRaise(){
        int raiseLine = current().line;
        int raiseCol = current().col;
        std::string srcLine = getLine(raiseLine);

        advance();   // raise

        if (!check(TokenType::Identifier)){
            raise(EX_TYPE, "Expected exception name after 'raise'", raiseLine);
        }
        Token nameToken = advance();
        std::string exceptionName = nameToken.value;
        int nameCol = nameToken.col;

        // ?
        bool known = _knownExceptions.count(exceptionName) > 0;
        if (!known){
            for (const auto& e : exceptions){
                if (e == exceptionName){ known = true; break; }
            }
        }
        if (!known){
            // ??nameToken.col?
            raise(EX_NAME, "'" + exceptionName + "' is not a known exception type",
                nameToken.line, nameToken.col, "unknown exception type");
        }

        eat(TokenType::LParen);
        AstNodePtr msg = parseExpression();
        eat(TokenType::RParen);

        // ?span
        // span 1se ? ?
        int col1Start = raiseCol;
        int col1Len = 5;
        // span 2?')' ?';' ?
        int col2Start = nameCol;
        int semiPos = (int)srcLine.find(';', nameCol);
        if (semiPos < 0) semiPos = (int)srcLine.size();
        int col2Len = semiPos - col2Start;
        if (col2Len <= 0) col2Len = (int)exceptionName.size();

        eat(TokenType::Semicolon);

        // ??
        std::vector<std::string> locals;
        std::set<std::string> seen;
        std::size_t base = _functionScopeBase.empty() ? 0 : _functionScopeBase.back();
        for (std::size_t si = base; si < _scopeVarStack.size(); ++si){
            for (const auto& v : _scopeVarStack[si]){
                if (seen.insert(v).second){
                    locals.push_back(v);
                }
            }
        }

        return std::make_shared<RaiseNode>(
            exceptionName, msg,
            _fileName, srcLine, raiseLine,
            col1Start, col1Len, col2Start, col2Len,
            locals);
    }

    // ---------------- lambda ----------------
    AstNodePtr parseLambda(){
        int startLine = current().line;          // ?
        std::string retType = parseTypeName(true); // ??parseTypeName ?

        bool savedAsync = _inAsyncContext;
        _inAsyncContext = false; // ?Lambda ?await

        // ?lambda ?return ?lambda 
        std::string savedRet = _currentFnReturnType;
        _currentFnReturnType = retType;

        eat(TokenType::LParen);
        std::vector<LambdaParam> params;

        if (!check(TokenType::RParen)){
            do {
                LambdaParam p;
                // ??constnst T arg`
                if (check(TokenType::KwConst)){ p.isConst = true; advance(); }

                // ??`Type(Identifier)` ?+ ?
                //   any(x) / Foo(bar) / List<int>(items)
                //   ?
                //     1. ?token ?LParen
                //     2. ?Identifier
                //     3. ?RParen
                //     4. ?Identifier ?
                bool sugarForm = false;
                if (peek(1).type == TokenType::LParen
                    && peek(2).type == TokenType::Identifier
                    && peek(3).type == TokenType::RParen){
                    const std::string& inner = peek(2).value;
                    bool innerIsType =
                        _knownClasses.count(inner) > 0
                        || _knownInterfaces.count(inner) > 0
                        || _knownEnums.count(inner) > 0
                        || _templateParams.count(inner) > 0
                        || _knownExceptions.count(inner) > 0;
                    if (!innerIsType){
                        sugarForm = true;
                    }
                }

                if (sugarForm){
                    // `Type(name)` ?`(name)`
                    p.type = parseTypeName(true);
                    eat(TokenType::LParen);
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX,
                              "Expected parameter name in lambda",
                              current().line);
                    }
                    p.name = advance().value;
                    eat(TokenType::RParen);
                } else {
                    // ????Identifier?`)` ?`,`
                    //   ny(x) => x * x` ?`x`
                    //       `any(a, b) => a + b` ?`a` / `b`
                    //   ?Identifier ?
                    bool nakedName = false;
                    if (check(TokenType::Identifier)
                        && (peek(1).type == TokenType::RParen
                            || peek(1).type == TokenType::Comma)){
                        const std::string& nm = current().value;
                        bool isKnownType =
                            _knownClasses.count(nm) > 0
                            || _knownInterfaces.count(nm) > 0
                            || _knownEnums.count(nm) > 0
                            || _knownExceptions.count(nm) > 0
                            || _templateParams.count(nm) > 0
                            || _knownNamespaces.count(nm) > 0;
                        if (!isKnownType) nakedName = true;
                    }

                    if (nakedName){
                        // ?any?
                        p.name = advance().value;
                        p.type = "any";
                    } else {
                        // ?
                        p.type = parseTypeName();
                        if (check(TokenType::Identifier)){
                            p.name = advance().value;
                        } else {
                            p.name = "_" + std::to_string(params.size());
                        }
                    }
                }

                // ?lambda ?
                if (match(TokenType::ArrowRight)){
                    p.constraint = parseConstraint();
                }
                params.push_back(p);
            } while (match(TokenType::Comma));
        }
        eat(TokenType::RParen);

        eat(TokenType::Arrow);       // =>

        // ??ref ?
        bool byRef = false;
        if (match(TokenType::KwRef)){
            byRef = true;
        }

        // ??lambda 1?
        _scopeVarStack.push_back({});
        for (const auto& p : params){
            _scopeVarStack.back().push_back(p.name);
            _parseVarTypes[p.name] = p.type;   // ?
        }

        // ============================================================
        // ??
        //   1) `=> { ... }`      ?block body
        //   2) `=> expr`          ??body?
        // ============================================================
        if (check(TokenType::LBrace)){
            // ---- ?1ck ----
            advance();   // {
            auto body = std::make_shared<BlockNode>();
            parseBlockInto(body);
            eat(TokenType::RBrace);

            _scopeVarStack.pop_back();
            _inAsyncContext = savedAsync;        // ??
            _currentFnReturnType = savedRet;     // ??
            return std::make_shared<LambdaNode>(
                retType, params, body, byRef, startLine);
        }

        // ---- ?2?----
        //   ??void ?
        //     ?
        if (retType == "void"){
            _scopeVarStack.pop_back();
            raise(EX_TYPE,
                  "single-expression lambda requires a non-void return type; "
                  "use `void(...) => { ... }` for a void lambda",
                  startLine);
        }

        AstNodePtr expr = parseExpression();
        _scopeVarStack.pop_back();

        // ?`{ return expr; }`
        auto body = std::make_shared<BlockNode>();
        // ?7?parseStatementInto?
        body->add(std::make_shared<ReturnNode>(
            voxWrapOpt(expr, retType), startLine));

        _inAsyncContext = savedAsync;            // ??
        _currentFnReturnType = savedRet;         // ??

        return std::make_shared<LambdaNode>(
            retType, params, body, byRef, startLine);
    }

    bool takePrivateFlag(){
        const bool p = _nextDeclPrivate || _privateNsDepth > 0;
        _nextDeclPrivate = false;
        return p;
    }

    // ---------------- class ----------------
    AstNodePtr parseClass(bool isInterface = false, bool isCanAppend = false, bool isAppend = false,
                      const std::string& nsPrefix = ""){
        int classLine = current().line;
        bool isPriv = takePrivateFlag();
        advance();
        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected class name", classLine);
        }
        Token nameTok = advance();

        // ================= ?/ Append ?=================
        std::string scopeKey = !nsPrefix.empty() ? nsPrefix : _moduleKey;
        std::string fullKey = scopeKey.empty()
            ? nameTok.value
            : (scopeKey + "::" + nameTok.value);

        if (!isAppend){
            auto it = _declaredClasses.find(fullKey);
            if (it != _declaredClasses.end()){
                raise(EX_NAME,
                      "class '" + nameTok.value + "' is already declared as '" +
                      (it->second == "canAppend" ? "CanAppend" : "class") + "'",
                      classLine);
            }
            _declaredClasses[fullKey] = isCanAppend ? "canAppend" : "class";
            if (isCanAppend){
                _canAppendClasses[nameTok.value] = classLine;
            }
        } else {
            if (!_canAppendClasses.count(nameTok.value)){
                raise(EX_NAME,
                      "cannot 'Append' to class '" + nameTok.value +
                      "': it is not declared as 'CanAppend'",
                      classLine);
            }
            if (isAppend){
                if (!_canAppendClasses.count(nameTok.value)){
                    raise(EX_NAME, "cannot 'Append' to class '" + nameTok.value +
                        "': it is not declared as 'CanAppend'", classLine);
                }
                // ??Append ?CanAppend ?
                //   ?bases ?LParen ?bases ?
            }
        }
        // ============================================================

        // 171?_classToNamespace?14?typeCheckStmt ?
        // ?parseClass ?nsPrefix ?_moduleKey ?
        // ?_moduleKey ?
        // ?`Random` / `Path` ?
        {
            std::string regNs = !nsPrefix.empty() ? nsPrefix : _moduleKey;
            if (!regNs.empty()){
                _classToNamespace[nameTok.value].insert(regNs);
            }
        }

        _knownClasses.insert(nameTok.value);
        auto cls = std::make_shared<ClassNode>(nameTok.value, std::vector<std::string>{}, classLine);
        cls->isPrivate = isPriv;
        if (isPriv) _privateClasses.insert(nameTok.value);
        cls->isCanAppend = isCanAppend;
        cls->isAppend = isAppend;

        if (isCanAppend){
            _canAppendBases[nameTok.value] = cls->bases;   // ??CanAppend ?
        }

        if (match(TokenType::LParen)){
            if (!check(TokenType::RParen)){
                do {
                    // ??a.b.C ?
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX, "Expected base class name", current().line);
                    }
                    Token btok = advance();
                    std::string rawPath = btok.value;      // ??
                    std::string baseName = rawPath;
                    const std::string origBase = btok.value;

                    // 7417edit ?vox_mod_Code_edit?
                    auto nsIt = _namespaceAliases.find(baseName);
                    if (nsIt != _namespaceAliases.end()){
                        baseName = nsIt->second;
                    }

                    // ?ndow.ui.Base
                    while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier){
                        advance();                 // ?.
                        Token seg = advance();

                        // ??window" + "." + "ui" = "window.ui"
                        std::string candidate = rawPath + "." + seg.value;
                        auto aliasIt = _namespaceAliases.find(candidate);
                        if (aliasIt != _namespaceAliases.end()){
                            baseName = aliasIt->second;
                            rawPath = candidate;
                            continue;
                        }

                        // ?
                        baseName += "::" + seg.value;
                        rawPath = candidate;
                    }

                    // ?mespace ?
                    if (!baseName.empty() && _knownNamespaces.count(baseName) > 0 &&
                        baseName.find("::") == std::string::npos){
                        baseName += "::" + origBase;
                    }
                    // ????
                    if (baseName.find("::") == std::string::npos){
                        auto rn = resolveClassNamespace(baseName, btok.line);
                        if (rn.has_value() && !rn->empty()) baseName = *rn + "::" + baseName;
                    }
                    cls->bases.push_back(baseName);

                    // ??interface?
                    std::string shortName = baseName;
                    auto pos = shortName.rfind("::");
                    if (pos != std::string::npos) shortName = shortName.substr(pos + 2);

                    bool isIface = _knownInterfaces.count(shortName) > 0
                                || _knownInterfaces.count(baseName) > 0;
                    cls->baseIsInterface.push_back(isIface);
                } while (match(TokenType::Comma));
            }
            eat(TokenType::RParen);
        }

        for (const auto& b : cls->bases){
            if (b == "Exception"){
                _knownExceptions.insert(nameTok.value);
            }
        }

        if (isAppend && !cls->bases.empty()){
            auto it = _canAppendBases.find(nameTok.value);
            if (it != _canAppendBases.end() && it->second != cls->bases){
                std::string msg = "Append class '" + nameTok.value +
                                "' declares bases (";
                for (std::size_t i = 0; i < cls->bases.size(); ++i){
                    if (i > 0) msg += ", ";
                    msg += cls->bases[i];
                }
                msg += "), which differs from its CanAppend declaration (";
                for (std::size_t i = 0; i < it->second.size(); ++i){
                    if (i > 0) msg += ", ";
                    msg += it->second[i];
                }
                msg += "). Remove the '(-' from the Append block -"
                    "the base class is defined once by CanAppend.";
                raise(EX_TYPE, msg, classLine);
            }
        }
                
        // ??+ ?super ?
        std::string savedCls = _currentClassName;
        _currentClassName = nameTok.value;

        {
            auto& directClassBases = _classBaseLists[nameTok.value];
            directClassBases.clear();
            for (std::size_t i = 0; i < cls->bases.size(); ++i){
                bool isIface = (i < cls->baseIsInterface.size())
                               ? cls->baseIsInterface[i] : false;
                if (isIface) continue;
                directClassBases.push_back(cls->bases[i]);
                if (!_classBaseMap.count(nameTok.value))
                    _classBaseMap[nameTok.value] = cls->bases[i];
            }
        }

        eat(TokenType::LBrace);

        std::string currentAccess = "public";
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            // 11?
            std::vector<Attribute> memberAttrs;
            if (check(TokenType::At)){
                memberAttrs = parseAttributes();
            }
            
            if (check(TokenType::KwPublic) || check(TokenType::KwPrivate) ||
                check(TokenType::KwProtected)){
                currentAccess = advance().value;
            }

            // ??signal ublic signal e();`
            if (check(TokenType::KwSignal)){
                int sigLine = current().line;
                advance();  // signal
                
                if (isAppend){
                    raise(EX_SYNTAX,
                          "Append block cannot declare signals",
                          sigLine);
                }

                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX,
                          "Expected signal name after 'signal'",
                          sigLine);
                }
                Token sigName = advance();
                auto sigParams = parseParamList();
                eat(TokenType::Semicolon);

                ClassSignal sig;
                sig.access = currentAccess;
                sig.name   = sigName.value;
                sig.params = sigParams;
                sig.line   = sigName.line;
                cls->signals.push_back(sig);

                currentAccess = "public";
                continue;
            }

            if (check(TokenType::KwFriend)){
                advance();
                std::vector<std::string> friendNames;
                if (check(TokenType::Mul)){
                    advance();
                    friendNames.push_back("*");
                } else {
                    do {
                        if (!check(TokenType::Identifier)){
                            raise(EX_SYNTAX, "Expected method name after 'friend'", current().line);
                        }
                        Token friendTok = advance();
                        friendNames.push_back(friendTok.value);
                    } while (match(TokenType::Comma));
                }
                FriendPermission perm;
                if (match(TokenType::Colon)) {
                    bool sawRead = false, sawWrite = false;
                    do {
                        if (!check(TokenType::Identifier)) {
                            throwAtLine(EX_SYNTAX, "Expected 'read' or 'write' after ':' in friend declaration", current().line);
                        }
                        Token p = advance();
                        if (p.value == "read") sawRead = true;
                        else if (p.value == "write") sawWrite = true;
                        else throwAtLine(EX_SYNTAX, "friend permission must be 'read' or 'write', got '" + p.value + "'", p.line);
                    } while (match(TokenType::Comma));
                    perm.read = sawRead;
                    perm.write = sawWrite;
                }
                eat(TokenType::Semicolon);
                for (const auto& fn : friendNames) {
                    if (fn == "*") {
                        cls->allowAppendFriend = true;
                        cls->appendFriendPermissions["*"] = perm;
                    } else {
                        cls->appendFriendMethods.insert(fn);
                        cls->appendFriendPermissions[fn] = perm;
                        cls->appendFriendLocations[fn] = {current().line, current().col};
                    }
                }
                currentAccess = "public";
                continue;
            }

            bool isStatic = false;
            bool isOverride = false;
            bool isAbstractMethod = false;
            bool isFieldConst = false;                        // ?
            while (check(TokenType::KwStatic) || check(TokenType::KwOverride)
                || check(TokenType::KwAbstract) || check(TokenType::KwConst)){
                if (check(TokenType::KwStatic)) { isStatic = true; advance(); }
                else if (check(TokenType::KwOverride)){
                    if (isAppend){
                        raise(EX_SYNTAX,
                              "Append methods cannot be 'override' "
                              "(only subclasses can override)",
                              current().line);
                    }
                    isOverride = true; advance();
                }
                else if (check(TokenType::KwAbstract)){ isAbstractMethod = true; advance(); }
                else { isFieldConst = true; advance(); }
            }

            // ??weak ?
            bool isFieldWeak = false;
            if (match(TokenType::KwWeak)) {
                isFieldWeak = true;
            }

            std::string returnType;
            bool haveType = false;

            if (check(TokenType::KwSelf)){
                returnType = nameTok.value;
                advance();
                haveType = true;
            } else if (isContainerStart(current().type)){
                returnType = parseTypeName();
                haveType = true;
            } else if (isTypeKeyword(current().type)){
                returnType = parseTypeName();
                haveType = true;
            } else if (check(TokenType::Identifier)){
                std::size_t i = 1;
                // ?.Identifier ?
                while (_pos + i + 1 < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Dot &&
                    _tokens[_pos + i + 1].type == TokenType::Identifier){
                    i += 2;
                }
                // ?<...>
                if (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Less){
                    int depth = 1;
                    i++;
                    while (_pos + i < _tokens.size() && depth > 0){
                        TokenType t = _tokens[_pos + i].type;
                        if (t == TokenType::Less) depth++;
                        else if (t == TokenType::Greater) depth--;
                        else if (t == TokenType::Shr) depth -= 2;
                        else if (t == TokenType::END) break;
                        i++;
                    }
                }
                // ipe[]ipe[][]
                while (_pos + i + 1 < _tokens.size() && _tokens[_pos + i].type == TokenType::LBracket && _tokens[_pos + i + 1].type == TokenType::RBracket){
                    i += 2;
                }

                // ??
                while (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Question){
                    i++;
                }

                // ?Identifier?
                if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Identifier){
                    returnType = parseTypeName();
                    haveType = true;
                }
            }

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected member name in class body", current().line);
            }
            Token memName = advance();

            // ???
            if (memName.value == nameTok.value) {
                raise(EX_NAME, 
                      "member name '" + memName.value + "' conflicts with the class name. "
                      "In C++, a member function with the same name as its class is treated as a constructor. "
                      "Use '_init_' for constructors instead. (^_^)", 
                      memName.line);
            }

            if (check(TokenType::LParen)){
                ClassMethod m;
                m.access = currentAccess;
                m.isStatic = isStatic;
                m.isOverride = isOverride;
                m.isCtor = (memName.value == "_init_");
                m.isDtor = (memName.value == "_del_");   // ?

                if (isAppend && m.isCtor){
                    raise(EX_SYNTAX,
                          "Append block cannot define constructor",
                          memName.line);
                }
                if (isAppend && m.isDtor){
                    raise(EX_SYNTAX,
                          "Append block cannot define destructor",
                          memName.line);
                }
                if (isAppend && m.isAbstract){
                    raise(EX_SYNTAX,
                          "Append methods cannot be 'abstract'",
                          memName.line);
                }

                m.isAbstract = isAbstractMethod;
                m.returnType = m.isCtor ? "" : returnType;
                m.name = m.isCtor ? nameTok.value : memName.value;
                m.line = memName.line;
                m.params = parseParamList();

                // ?? e` / `: self.e` / `: super.e`
                if (check(TokenType::Colon)){
                    advance();

                    // ?Identifier / self / super
                    std::string first;
                    if (check(TokenType::Identifier)){
                        first = advance().value;
                    } else if (check(TokenType::KwSelf)){
                        first = "self";
                        advance();
                    } else if (check(TokenType::KwSuper)){
                        first = "super";
                        advance();
                    } else {
                        raise(EX_SYNTAX,
                              "Expected signal name after ':'",
                              current().line);
                    }

                    std::string sigName = first;
                    while (check(TokenType::Dot) &&
                           peek(1).type == TokenType::Identifier){
                        advance();
                        Token seg = advance();
                        sigName += "." + seg.value;
                    }

                    // ?
                    std::string shortName = sigName;
                    auto dotPos = sigName.rfind('.');
                    if (dotPos != std::string::npos){
                        shortName = sigName.substr(dotPos + 1);
                    }

                    m.subscribesTo.push_back(sigName);
                    m.subscribesToShort.push_back(shortName);
                }

                // ??const? const { ... }`
                if (match(TokenType::KwConst)){
                    m.isConst = true;
                    // ?/ ?const
                    if (m.isCtor){
                        raise(EX_TYPE,
                            "constructor cannot be declared const",
                            m.line);
                    }
                    if (m.isDtor){
                        raise(EX_TYPE,
                            "destructor cannot be declared const",
                            m.line);
                    }
                }

                // ?_del_ 13?
                if (m.isDtor){
                    if (!m.params.empty()){
                        raise(EX_TYPE,
                            cls->name + "._del_() must take 0 parameters",
                            m.line);
                    }
                    if (!m.returnType.empty() && m.returnType != "void"){
                        raise(EX_TYPE,
                            cls->name + "._del_() must return 'void'",
                            m.line);
                    }
                    if (isInterface){
                        raise(EX_TYPE,
                            "interface '" + cls->name + "' cannot declare '_del_'",
                            m.line);
                    }
                }

                if (isAbstractMethod){
                    // ?abstract ?
                    if (!match(TokenType::Semicolon)){
                        raise(EX_TYPE,
                            "abstract method '" + m.name + "' must not have a body",
                            m.line);
                    }
                    m.body = std::make_shared<BlockNode>();
                    // m.hasBody ?false
                } else if (match(TokenType::Semicolon)){
                    m.body = std::make_shared<BlockNode>();
                    // m.hasBody ?false
                } else {
                    m.hasBody = true;
                    _scopeVarStack.push_back({});
                    for (const auto& p : m.params){
                        _scopeVarStack.back().push_back(p.name);
                        _parseVarTypes[p.name] = p.type;   // ?xInferType 
                    }
                    m.body = std::make_shared<BlockNode>();
                    bool savedAppend = _inAppendContext;
                    std::string savedHost = _currentAppendHostClass;
                    // ??return ?
                    std::string savedRet = _currentFnReturnType;
                    _currentFnReturnType = m.returnType;

                    if (isAppend){
                        _inAppendContext = true;
                        _currentAppendHostClass = nameTok.value;
                    }
                    // ??`{ ... }` ?
                    parseBlockOrStatementInto(m.body);
                    _inAppendContext = savedAppend;
                    _currentAppendHostClass = savedHost;
                    _currentFnReturnType = savedRet;      // ??
                    _scopeVarStack.pop_back();
                }
                if (m.name == "_init_"){
                    bool valRet = false;
                    std::function<void(const AstNodePtr&)> scanRet = [&](const AstNodePtr& n){
                        if (!n) return;
                        if (auto r = std::dynamic_pointer_cast<ReturnNode>(n)){
                            if (r->expression) valRet = true;
                        }
                        for (const auto& c : getChildren(n)) scanRet(c);
                    };
                    scanRet(m.body);
                    if (valRet || (!m.returnType.empty() && m.returnType != "void")){
                        raise(EX_TYPE,
                            nameTok.value + "._init_() must return 'void'; constructors cannot return a value -use _new_ for conversions",
                            m.line);
                    }
                }
                if (false && !m.returnType.empty() && m.returnType != "void"){
                    raise(EX_TYPE,
                        nameTok.value + "._init_() must return 'void', got '" + m.returnType +
                        "'; constructors cannot return a value -use _new_ for conversions",
                        m.line);
                }
                cls->methods.push_back(std::move(m));
            } else {
                if (isAppend){
                    raise(EX_SYNTAX,
                          "Append block cannot declare fields",
                          memName.line);
                }

                // ?
                ClassField f;
                f.access = currentAccess;
                f.isStatic = isStatic;
                f.isConst = isFieldConst;              // ?
                f.typeName = returnType;
                f.line = memName.line;
                for (const auto& at : memberAttrs) if (at.name == "reactive") f.isReactive = true;
                // ??weak "weak "
                if (isFieldWeak) {
                    // ?ak 1?shared_ptr ?weak_ptr ?expired
                    std::string raw      = f.typeName;
                    std::string shortRaw = raw;
                    auto p = shortRaw.rfind("::");
                    if (p != std::string::npos) shortRaw = shortRaw.substr(p + 2);

                    vox_shared_types().insert(raw);
                    vox_shared_types().insert(shortRaw);

                    f.typeName = "weak " + raw;
                }
                f.name = memName.value;
                f.init = nullptr;
                if (match(TokenType::Colon)) f.accessor = parseAccessorSpec(f.typeName, f.name);
                // ??
                checkAccessorConstraintConflict(f.name, f.accessor);
                if (match(TokenType::ArrowRight)){
                    f.constraint = parseConstraint();
                }
                if (match(TokenType::Equal)){
                    f.init = voxWrapOpt(parseInitializerExpr(f.typeName), f.typeName);
                }
                cls->fields.push_back(std::move(f));

                // ? name [= init]
                while (match(TokenType::Comma)){
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX,
                              "Expected field name after ','",
                              current().line);
                    }
                    Token n = advance();
                    ClassField f2;
                    f2.access = currentAccess;
                    f2.isReactive = f.isReactive;
                    f2.isStatic = isStatic;
                    f2.isConst = isFieldConst;         // ?
                    f2.typeName = returnType;
                    f2.name = n.value;
                    f2.line = n.line;
                    f2.init = nullptr;
                    if (match(TokenType::Colon)) f2.accessor = parseAccessorSpec(f2.typeName, f2.name);
                    // ??
                    checkAccessorConstraintConflict(f2.name, f2.accessor);
                    if (match(TokenType::ArrowRight)){
                        f2.constraint = parseConstraint();
                    }
                    if (match(TokenType::Equal)){
                        f2.init = voxWrapOpt(parseInitializerExpr(f2.typeName), f2.typeName);
                    }
                    cls->fields.push_back(std::move(f2));
                }
                eat(TokenType::Semicolon);
            }

            currentAccess = "public";
        }
                // ========== interface ?==========
        if (isInterface){
            // ?
            if (cls->fields.size() > 0){
                raise(EX_TYPE,
                      "Interface '" + nameTok.value + "' cannot have fields",
                      classLine);
            }
            // ?body
            for (const auto& m : cls->methods){
                if (m.body && m.body->statements.size() > 0){
                    raise(EX_TYPE,
                          "Interface method '" + m.name + "' cannot have a body",
                          classLine);
                }
            }
        }

        // ========== ?abstract ???abstract ==========
        for (const auto& m : cls->methods){
            if (m.isAbstract){ cls->isAbstract = true; break; }
        }

        // ========== ?public ==========
        static const std::set<std::string> kMagicMethods = {
            "_init_", "_del_", "_new_", "_add_", "_sub_", "_mul_", "_div_", "_mod_",
            "_eq_", "_hash_", "_string_", "_bool_", "_index_", "_call_", "_begin_",
            "_next_", "_done_", "_current_"
        };
        for (const auto& m : cls->methods){
            const std::string magicName = m.isCtor ? "_init_" : (m.isDtor ? "_del_" : m.name);
            if (m.access == "private" && kMagicMethods.count(magicName)){
                std::string lineStr = getLine(m.line);
                int col = (int)lineStr.find(m.name);
                if (col < 0) col = 0;
                throw CompileError(EX_TYPE,
                    "magic method '" + magicName + "' must be public",
                    _fileName, lineStr, m.line, col, (int)m.name.size(),
                    "private magic method");
            }
        }

        eat(TokenType::RBrace);
        _currentClassName = savedCls;
        return cls;
    
    }

    // ---------------- ?----------------
    std::vector<Param> parseParamList(){
        eat(TokenType::LParen);
        std::vector<Param> params;
        bool kwOnly = false;
        while (!check(TokenType::RParen) && !check(TokenType::END)){

            // '/' ?
            if (check(TokenType::Div)){
                advance();
                match(TokenType::Comma);
                for (auto& p : params) p.isPosOnly = true;
                continue;
            }

            // ?'*' ?
            if (check(TokenType::Mul) &&
                (peek(1).type == TokenType::Comma || peek(1).type == TokenType::RParen)){
                advance();
                match(TokenType::Comma);
                kwOnly = true;
                continue;
            }

            Param p;
            
            // ?@reactive ?
            if (check(TokenType::At)) {
                advance();
                if (check(TokenType::Identifier) && current().value == "reactive") {
                    advance();
                    p.isKwOnly = kwOnly;
                    p.line = current().line;

                    // @reactive ?
                    // `@reactive ref int x` / `@reactive &int x` 1?
                    if (check(TokenType::KwRef) || check(TokenType::Amp)){
                        advance();
                    }

                    std::string rawType = parseTypeName();
                    p.type = "Reactive<" + rawType + ">";
                    p.isRef = true;

                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX, "Expected parameter name", current().line);
                    }
                    p.name = advance().value;

                    if (match(TokenType::ArrowRight)){
                        p.constraint = parseConstraint();
                    }
                    if (match(TokenType::Equal)){
                        Token defTok = current();
                        p.defaultValue = parseExpression();
                        std::string defType = inferExprType(p.defaultValue);
                        if (!p.type.empty() && p.type != "?" && defType != "?" &&
                            !isAssignable(defType, p.type)) {
                            throwAtPos(EX_TYPE,
                                "default value for parameter '" + p.name + "' must be '" +
                                displayTypeName(p.type) + "', not '" + displayTypeName(defType) + "'",
                                defTok.line, defTok.col, (int)defTok.value.size());
                        }
                    }
                } else {
                    raise(EX_SYNTAX, "Expected 'reactive' after '@' in parameter", current().line);
                }
            } else {
                p.isKwOnly = kwOnly;
                if (check(TokenType::Mul)){ p.isVariadic = true; advance(); }

                // const / ref ?
                bool hasModifiers = true;
                while (hasModifiers) {
                    if (check(TokenType::Amp) || check(TokenType::KwRef)) { p.isRef = true; advance(); }
                    else if (check(TokenType::KwConst))                    { p.isConst = true; advance(); }
                    else                                                    { hasModifiers = false; }
                }

                // ??rseTypeName ?
                p.line = current().line;                     // ??

                if (check(TokenType::KwSelf)) p.type = advance().value;
                else                          p.type = parseTypeName();

                if (check(TokenType::Amp) || check(TokenType::KwRef)){ p.isRef = true; advance(); }

                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX, "Expected parameter name", current().line);
                }
                p.name = advance().value;

                if (match(TokenType::ArrowRight)){
                    p.constraint = parseConstraint();
                }

                if (match(TokenType::Equal)){
                    Token defTok = current();
                    p.defaultValue = parseExpression();
                    std::string defType = inferExprType(p.defaultValue);
                    if (!p.type.empty() && p.type != "?" && defType != "?" &&
                        !isAssignable(defType, p.type)) {
                        throwAtPos(EX_TYPE,
                            "default value for parameter '" + p.name + "' must be '" +
                            displayTypeName(p.type) + "', not '" + displayTypeName(defType) + "'",
                            defTok.line, defTok.col, (int)defTok.value.size());
                    }
                }
            }
            params.push_back(std::move(p));
            // ??C++ ?redeclaration?
            for (std::size_t pi = 0; pi + 1 < params.size(); ++pi){
                if (!params.back().name.empty() && params[pi].name == params.back().name){
                    raise(EX_NAME,
                          "duplicate parameter '" + params.back().name + "' in parameter list",
                          params.back().line);
                }
            }
            if (!match(TokenType::Comma)) break;
        }
        eat(TokenType::RParen);
        return params;
    }

    void parseBlockInto(std::shared_ptr<BlockNode> body){
        _scopeVarStack.push_back({});
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            parseStatementInto(body);
        }
        _scopeVarStack.pop_back();
    }

    // ?`{ ... }` ?body ?
    void parseBlockOrStatementInto(std::shared_ptr<BlockNode> body){
        if (match(TokenType::LBrace)){
            parseBlockInto(body);
            eat(TokenType::RBrace);
        } else {
            // ??
            _scopeVarStack.push_back({});
            parseStatementInto(body);
            _scopeVarStack.pop_back();
        }
    }

    // pe name(Params) ?Type(Params) name(Params)
    bool startsNestedFunction() const {
        if (!isTypeKeyword(current().type) &&
            !isContainerStart(current().type) &&
            !check(TokenType::Identifier)) return false;

        std::size_t i = 1;

        // pe(...) name(...)
        if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::LParen){
            int depth = 0;
            while (_pos + i < _tokens.size()){
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::END) return false;
                if (t == TokenType::LParen) depth++;
                else if (t == TokenType::RParen){
                    depth--;
                    if (depth == 0){
                        i++;
                        break;
                    }
                }
                i++;
            }

            while (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Question){
                i++;
            }

            if (_pos + i < _tokens.size() &&
                _tokens[_pos + i].type == TokenType::Identifier){

                // ?`ReturnType(ParamTypes) name(...)`
                // ?
                // `ReturnType(ParamTypes) name = lambda`
                // ?
                return _pos + i + 1 < _tokens.size() &&
                       _tokens[_pos + i + 1].type == TokenType::LParen;
            }
        }

        return false;
    }

    // ?
    AstNodePtr parseNestedFunction(){
        std::string retType = parseTypeName();     // ?
        std::string fname = advance().value;        // ?
        auto params = parseParamList();             // ?

        bool byRef = false;
        if (match(TokenType::Arrow)){               // ?=> ?
            if (match(TokenType::KwRef)){
                byRef = true;
            }
        }

        // ??parseFunctionDeclaration ?
        _scopeVarStack.push_back({});
        for (const auto& p : params){
            _scopeVarStack.back().push_back(p.name);
            _parseVarTypes[p.name] = p.type;   // ?
        }

        // ?621?return ?retType ?
        std::string savedRet = _currentFnReturnType;
        _currentFnReturnType = retType;

        eat(TokenType::LBrace);
        auto body = std::make_shared<BlockNode>();
        parseBlockInto(body);
        eat(TokenType::RBrace);

        _currentFnReturnType = savedRet;   // ??
        _scopeVarStack.pop_back();   // ??

        return std::make_shared<NestedFunctionNode>(
            retType, fname, params, body, byRef);
    }

    // ---------------- for ----------------
    AstNodePtr parseFor(){
        advance();
        eat(TokenType::LParen);

        AstNodePtr init = nullptr, cond = nullptr, step = nullptr;

        if (!check(TokenType::Semicolon)){
            if (startsDeclaration()){
                bool isConst = match(TokenType::KwConst);
                init = parseDeclarationBody(isConst);
            } else {
                init = parseSimpleStatement();
            }
        }
        eat(TokenType::Semicolon);

        if (!check(TokenType::Semicolon)){
            cond = parseExpression();
        }
        eat(TokenType::Semicolon);

        if (!check(TokenType::RParen)){
            step = parseSimpleStatement();
        }
        eat(TokenType::RParen);

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);

        return std::make_shared<ForNode>(init, cond, step, body);
    }

    AstNodePtr parseForeach(){
        int ln = current().line;
        advance(); // foreach

        eat(TokenType::LParen);

        // 1) ?
        //    a) ? int i, string j
        //    b) ?       int i, j, k
        std::vector<DeclInfo> decls;
        std::string lastType;
        do {
            std::string type;

            // ?Identifier?; ?,?lastType
            bool sharedType = (!lastType.empty()
                               && check(TokenType::Identifier)
                               && (peek(1).type == TokenType::Semicolon
                                   || peek(1).type == TokenType::Comma));

            if (sharedType){
                type = lastType;
            } else {
                type = parseTypeName();
            }

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected variable name in foreach declaration", current().line);
            }
            Token nameTok = advance();
            decls.push_back({type, nameTok.value, nameTok.line, nameTok.col});
            lastType = type;
        } while (match(TokenType::Comma));

        eat(TokenType::Semicolon);

        // ??class / struct?
        //   ?foreach ?codegen ?
        //   ?`pipe.move()` ?
        auto isDeclaredClassType = [&](const std::string& tn) -> bool {
            std::string t = tn;
            if (!t.empty() && t.back() == '?') t.pop_back();
            if (t.empty()) return false;
            if (t.find('<') != std::string::npos) return false;
            if (t.find('[') != std::string::npos) return false;
            if (_declaredClasses.count(t)) return true;
            std::string shortN = t;
            auto p = shortN.rfind("::");
            if (p != std::string::npos) shortN = shortN.substr(p + 2);
            for (const auto& kv : _declaredClasses){
                std::string k = kv.first;
                auto q = k.rfind("::");
                if (q != std::string::npos) k = k.substr(q + 2);
                if (k == shortN) return true;
            }
            return false;
        };

        // 2) in ?name in expr (, name in expr)*
        std::vector<ForeachVar> vars;
        do {
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected variable name in foreach 'in' clause", current().line);
            }
            Token nameTok = advance();
            std::string name = nameTok.value;

            if (!check(TokenType::KwIn)){
                raise(EX_SYNTAX, "Expected 'in' after variable name '" + name + "'", current().line);
            }
            advance(); // in

            Token iterStart = current();
            AstNodePtr iterable = parseExpression();
            Token iterEnd = current();
            int iterLen = 1;
            if (iterStart.line == iterEnd.line && iterEnd.col > iterStart.col) {
                iterLen = iterEnd.col - iterStart.col;
            }

            std::string type;
            bool found = false;
            for (const auto& d : decls){
                if (d.name == name){
                    type = d.type;
                    found = true;
                    break;
                }
            }
            if (!found){
                raise(EX_NAME, "'" + name + "' was not declared in foreach", nameTok.line);
            }

            vars.push_back({type, name, iterable});
            vars.back().line = iterStart.line;
            vars.back().col = iterStart.col;
            vars.back().len = iterLen;
            vars.back().isUserClass = isDeclaredClassType(type);
        } while (match(TokenType::Comma));

        // ??in ?
        for (const auto& d : decls) {
            bool found = false;
            for (const auto& v : vars) {
                if (v.name == d.name) { found = true; break; }
            }
            if (!found) {
                // ??throw CompileError ?raise?line ?col
                throw CompileError(EX_NAME, 
                    "variable '" + d.name + "' declared in foreach but has no 'in' clause",
                    _fileName, getLine(d.line), d.line, d.col, (int)d.name.size(), "");
            }
        }

        // ??foreach ?
        if (vars.size() > 1) {
            for (const auto& v : vars) {
                bool isNullable = !v.type.empty() &&
                    (v.type.back() == '?' || v.type == "any");

                if (isNullable) continue;

                int line = 0;
                int col = 0;
                for (const auto& d : decls) {
                    if (d.name == v.name) {
                        line = d.line;
                        col = d.col;
                        break;
                    }
                }

                warn(line,
                     "multi-variable 'foreach' variable '" + v.name +
                     "' has non-nullable type '" + v.type +
                     "'. When the iterable is shorter than others, it will hold "
                     "the default value (0 / \"\") instead of null. Use '" +
                     v.type + "?' if you need null.",
                     col,
                     static_cast<int>(v.name.size()));
            }
        }

        eat(TokenType::RParen);

        // ??optional ???T? ?deref
        std::vector<std::string> addedOptional;
        if (vars.size() > 1){
            for (const auto& v : vars){
                if (!v.type.empty() && v.type.back() == '?'){
                    if (_optionalLoopVars.insert(v.name).second){
                        addedOptional.push_back(v.name);
                    }
                }
            }
        }

        // ??foreach ?
        _scopeVarStack.push_back({});
        for (const auto& v : vars){
            _scopeVarStack.back().push_back(v.name);
        }

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);       // ??`{ ... }` ?

        _scopeVarStack.pop_back();

        // ??
        for (const auto& n : addedOptional){
            _optionalLoopVars.erase(n);
        }

        auto foreachNode = std::make_shared<ForeachNode>(vars, body);
        foreachNode->srcLine = ln;
        foreachNode->srcCol = 0;
        foreachNode->srcLen = 7; // "foreach"
        return foreachNode;
    }

    // ---------------- if / else if / else ----------------
    AstNodePtr parseIf(){
        // ?if ?traceback ?
        Token ifTok = current();
        std::string ifSource = getLine(ifTok.line);
        advance();

        eat(TokenType::LParen);

        AstNodePtr cond;
        if (auto ae = tryParseAssignExpr()){
            cond = ae;
        } else {
            cond = parseExpression();
        }

        eat(TokenType::RParen);

        auto thenBody = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(thenBody);

        AstNodePtr elseBranch = nullptr;
        if (match(TokenType::KwElse)){
            if (check(TokenType::KwIf)){
                elseBranch = parseIf();
            } else {
                auto elseBody = std::make_shared<BlockNode>();
                parseBlockOrStatementInto(elseBody);
                elseBranch = elseBody;
            }
        }

        return std::make_shared<IfNode>(
            cond,
            thenBody,
            elseBranch,
            ifTok.line,
            ifTok.col,
            _fileName,
            ifSource
        );
    }

    // ---------------- while ----------------
    AstNodePtr parseWhile(){
        int ln = current().line;
        advance();
        eat(TokenType::LParen);

        // ??`while (init; cond)` ?
        AstNodePtr cond;
        if (auto ae = tryParseAssignExpr()){
            cond = ae;
        } else {
            cond = parseExpression();
        }

        eat(TokenType::RParen);

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);

        return std::make_shared<WhileNode>(cond, body);
    }

    // ---------------- do-while ----------------
    AstNodePtr parseDoWhile(){
        int ln = current().line;
        advance();

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);

        if (!check(TokenType::KwWhile)){
            raise(EX_SYNTAX, "Expected 'while' after 'do' block", ln);
        }
        advance();
        eat(TokenType::LParen);

        // ??`do {} while (init; cond)` ?
        AstNodePtr cond;
        if (auto ae = tryParseAssignExpr()){
            cond = ae;
        } else {
            cond = parseExpression();
        }

        eat(TokenType::RParen);
        eat(TokenType::Semicolon);

        return std::make_shared<DoWhileNode>(body, cond);
    }
    
    // ---------------- try / catch / finally ----------------
    AstNodePtr parseTry(){
        int ln = current().line;
        advance();  // try

        // try ?
        eat(TokenType::LBrace);
        auto tryBody = std::make_shared<BlockNode>();
        parseBlockInto(tryBody);
        eat(TokenType::RBrace);

        // catch ?
        std::vector<CatchClause> catches;
        while (check(TokenType::KwCatch)){
            advance();  // catch
            eat(TokenType::LParen);

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected exception type in catch", current().line);
            }
            std::string excType = advance().value;

            std::string varName;
            if (check(TokenType::Identifier)){
                varName = advance().value;
            } else {
                varName = "_e";     // ?
            }
            eat(TokenType::RParen);

            eat(TokenType::LBrace);
            auto catchBody = std::make_shared<BlockNode>();
            parseBlockInto(catchBody);
            eat(TokenType::RBrace);

            catches.push_back({excType, varName, catchBody});
        }

        // finally
        std::shared_ptr<BlockNode> finallyBody = nullptr;
        if (match(TokenType::KwFinally)){
            eat(TokenType::LBrace);
            finallyBody = std::make_shared<BlockNode>();
            parseBlockInto(finallyBody);
            eat(TokenType::RBrace);
        }

        if (catches.empty() && !finallyBody){
            raise(EX_SYNTAX,
                "try must have at least one catch or finally",
                ln);
        }

        return std::make_shared<TryNode>(tryBody, catches, finallyBody);
    }

    void parseStatementInto(std::shared_ptr<BlockNode> body){
        if (check(TokenType::KwReturn)){
            int retLine = current().line;
            advance();
            bool isMainCtx = _currentFnReturnType.empty();   // ?= ?void main
            if (match(TokenType::Semicolon)){
                auto ret = std::make_shared<ReturnNode>(nullptr, retLine);
                ret->inMain = isMainCtx;
                body->add(ret);
            } else {
                AstNodePtr e = parseExpression();
                eat(TokenType::Semicolon);
                // ?optional ring f() { string? t; return t; }
                e = voxWrapOpt(e, _currentFnReturnType);
                auto ret = std::make_shared<ReturnNode>(e, retLine);
                ret->inMain = isMainCtx;   // ??if/while ?return 1; ?
                body->add(ret);
            }
        } else if (check(TokenType::KwRaise)){
            body->add(parseRaise());
        } else if (check(TokenType::KwFor)){
            body->add(parseFor());
        } else if (check(TokenType::KwForeach)){
            body->add(parseForeach());
        } else if (check(TokenType::KwIf)){
            body->add(parseIf());
        } else if (check(TokenType::KwWhile)){
            body->add(parseWhile());
        } else if (check(TokenType::KwDo)){
            body->add(parseDoWhile());
        } else if (check(TokenType::KwTry)){
            body->add(parseTry());
        } else if (check(TokenType::KwSwitch)){
            body->add(parseSwitch());
        } else if (check(TokenType::KwWith)){          // ?
            body->add(parseWith());
        } else if (check(TokenType::KwBreak)){
            int ln = current().line;   // ?
            advance();
            eat(TokenType::Semicolon);
            body->add(std::make_shared<BreakNode>(ln));
        } else if (check(TokenType::KwContinue)){
            int ln = current().line;   // ?
            advance();
            eat(TokenType::Semicolon);
            body->add(std::make_shared<ContinueNode>(ln));
        } else if (startsNestedFunction()){
            // ?pe name(...) { ... }
            //   ?startsDeclaration() ?
            //   ?`void test2(`  `void test2;`
            body->add(parseNestedFunction());
        } else if (startsDeclaration()){
            bool isConst = match(TokenType::KwConst);
            AstNodePtr decl = parseDeclarationBody(isConst);
            eat(TokenType::Semicolon);
            body->add(decl);

            // ??
            if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                if (!_scopeVarStack.empty()){
                    for (const auto& n : v->names){
                        _scopeVarStack.back().push_back(n);
                        _parseVarTypes[n] = v->typeName;
                    }
                }
            }
        } else if (check(TokenType::Identifier)
                   || check(TokenType::KwSelf)
                   || check(TokenType::KwSuper)
                   || check(TokenType::KwOther)
                   || check(TokenType::KwAwait)
                   || check(TokenType::KwDelete)
                   || check(TokenType::KwNew)){
            int exprStmtCol = current().col;
            AstNodePtr exprStmt = parseExpressionStatement();
            if (auto an = std::dynamic_pointer_cast<AssignmentNode>(exprStmt)) {
                if (an->col <= 0) an->col = exprStmtCol;
            }
            body->add(exprStmt);
        } else {
            raise(EX_SYNTAX,
                "Expected statement, but encountered "
                + tokenTypeName(current().type),
                current().line);
        }
    }

    // ---------------- switch / case / default ----------------
    AstNodePtr parseSwitch(){
        int ln = current().line;
        advance();  // switch
        eat(TokenType::LParen);
        AstNodePtr expr = parseExpression();
        eat(TokenType::RParen);
        eat(TokenType::LBrace);

        std::vector<SwitchCase> cases;
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            if (check(TokenType::KwCase)){
                advance();
                AstNodePtr value = nullptr;
                std::string bareTypeCase;
                bool isBareTypeCase = isTypeKeyword(current().type) || isContainerStart(current().type);
                if (!isBareTypeCase && check(TokenType::Identifier)) {
                    const std::string nm = current().value;
                    const bool knownType = nm == "VoxObject" || _knownClasses.count(nm) ||
                                           _knownInterfaces.count(nm) || _knownEnums.count(nm) ||
                                           _knownExceptions.count(nm) || _typeAliases.count(nm);
                    const bool followedByColon = peek(1).type == TokenType::Colon ||
                        (peek(1).type == TokenType::Identifier && peek(1).value == "when");
                    isBareTypeCase = knownType && followedByColon;
                }
                if (isBareTypeCase) {
                    bareTypeCase = parseTypeName();
                } else {
                    value = parseExpression();
                }
                
                AstNodePtr whenCond = nullptr;
                // ??when ?when ?Identifier?
                if (check(TokenType::Identifier) && current().value == "when" && peek(1).type != TokenType::Colon) {
                    advance(); // ?when
                    
                    bool isType = isTypeKeyword(current().type) || isContainerStart(current().type);
                    if (!isType && check(TokenType::Identifier) &&
                        (_knownClasses.count(current().value) > 0 || current().value == "VoxObject" ||
                         _typeAliases.count(current().value) > 0) &&
                        peek(1).type != TokenType::LParen) {
                        isType = true;
                    }
                    
                    if (isType) {
                        // `when int` ?
                        std::string typeName = parseTypeName();
                        whenCond = std::make_shared<IsNode>(expr, typeName, current().line);
                        
                        while (check(TokenType::AmpAmp) || check(TokenType::PipePipe)) {
                            Token opTok = current();
                            advance();
                            AstNodePtr right = parseExpression();
                            whenCond = std::make_shared<BinaryNode>(whenCond, opTok.type, right, opTok.line, opTok.col);
                        }
                    } else {
                        whenCond = parseExpression();
                    }
                }
                
                eat(TokenType::Colon);
                auto body = std::make_shared<BlockNode>();
                while (!check(TokenType::KwCase) &&
                    !check(TokenType::KwDefault) &&
                    !check(TokenType::RBrace) &&
                    !check(TokenType::END)){
                    parseStatementInto(body);
                }
                cases.push_back({value, whenCond, body, bareTypeCase});
            } else if (check(TokenType::KwDefault)){
                advance();
                
                AstNodePtr whenCond = nullptr;
                if (check(TokenType::Identifier) && current().value == "when" && peek(1).type != TokenType::Colon) {
                    advance(); // ?when
                    bool isType = isTypeKeyword(current().type) || isContainerStart(current().type);
                    if (!isType && check(TokenType::Identifier) &&
                        (_knownClasses.count(current().value) > 0 || current().value == "VoxObject" ||
                         _typeAliases.count(current().value) > 0) &&
                        peek(1).type != TokenType::LParen) {
                        isType = true;
                    }
                    if (isType) {
                        std::string typeName = parseTypeName();
                        whenCond = std::make_shared<IsNode>(expr, typeName, current().line);
                        while (check(TokenType::AmpAmp) || check(TokenType::PipePipe)) {
                            Token opTok = current();
                            advance();
                            AstNodePtr right = parseExpression();
                            whenCond = std::make_shared<BinaryNode>(whenCond, opTok.type, right, opTok.line, opTok.col);
                        }
                    } else {
                        whenCond = parseExpression();
                    }
                }
                
                eat(TokenType::Colon);
                auto body = std::make_shared<BlockNode>();
                while (!check(TokenType::KwCase) &&
                    !check(TokenType::RBrace) &&
                    !check(TokenType::END)){
                    parseStatementInto(body);
                }
                cases.push_back({nullptr, whenCond, body});
            } else {
                raise(EX_SYNTAX,
                    "Expected 'case' or 'default' in switch body",
                    current().line);
            }
        }
        eat(TokenType::RBrace);

        return std::make_shared<SwitchNode>(expr, cases, ln);
    }

    // ---------------- with ----------------
    AstNodePtr parseWith(){
        int ln = current().line;
        advance();   // with
        eat(TokenType::LParen);

        std::string typeName;
        std::string varName;
        AstNodePtr init = nullptr;

        // ??(Type name = init) ?(name = init)
        std::size_t save = _pos;
        bool isDecl = false;

        if (check(TokenType::Identifier) && peek(1).type == TokenType::Identifier){
            // E?Type name =
            if (peek(2).type == TokenType::Equal){
                typeName = advance().value;
                varName  = advance().value;
                advance(); // ?=
                isDecl = true;
            }
        } else if (check(TokenType::Identifier) && peek(1).type == TokenType::Equal){
            // E?name =
            varName = advance().value;
            advance(); // ?=
            isDecl = true;
        }

        if (isDecl){
            init = parseExpression();
        } else {
            // ?th (Draw())
            init = parseExpression();
        }
        
        eat(TokenType::RParen);

        eat(TokenType::LBrace);
        auto body = std::make_shared<BlockNode>();
        parseBlockInto(body);
        eat(TokenType::RBrace);

        return std::make_shared<WithNode>(typeName, varName, init, body, ln);
    }

    // ---------------- signal ----------------
    // ?prefix?namespace ?"ns::"?
    //   namespace ?signal ?signal ?
    AstNodePtr parseSignal(const std::string& prefix = ""){
        int ln = current().line;
        advance();   // signal

        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected signal name after 'signal'", ln);
        }
        std::string shortName = advance().value;
        std::string fullName  = prefix.empty() ? shortName : (prefix + shortName);

        // amespace ?e ?e ?
        if (_signalSignatures.count(fullName)){
            raise(EX_NAME,
                  "signal '" + fullName + "' is already declared",
                  ln);
        }
        // ???
        if (prefix.empty()){
            if (_voxFunctionNames.count(shortName) ||
                _knownClasses.count(shortName) ||
                _globalVarNames.count(shortName)){
                raise(EX_NAME,
                      "signal '" + shortName + "' conflicts with an existing "
                      "function / class / variable",
                      ln);
            }
        }

        auto params = parseParamList();
        eat(TokenType::Semicolon);

        // ignalDeclNode ++ ?namespace ?
        _signalSignatures[fullName] = params;
        return std::make_shared<SignalDeclNode>(shortName, params, ln);
    }

    // ---------------- ?----------------
    AstNodePtr parseExpression(){
        AstNodePtr cond = parsePipePipe();

        // ????
        if (check(TokenType::NullCoalescing)) {
            Token opTok = current();
            advance();

            AstNodePtr right = parseExpression();

            return std::make_shared<NullCoalesceNode>(
                cond,
                right,
                opTok.line,
                opTok.col
            );
        }

        // ?Python ?`? if ?else ?`
        //   ?`?? ? : ?`
        //   ?cond ??"?if
        if (check(TokenType::KwIf)) {
            Token ifTok = current();
            advance(); // ?if
            
            // ?parseExpression ?
            AstNodePtr condition = parseExpression();
            
            eat(TokenType::KwElse); // ?else
            
            // ??"?a if b else c if d else e?
            AstNodePtr elseExpr = parseExpression(); 
            
            auto tn = std::make_shared<TernaryNode>(condition, cond, elseExpr);
            tn->srcLine = ifTok.line;
            tn->srcCol = ifTok.col;
            tn->srcLen = 2;
            return tn;
        }
        
        //  `?? ? : ?`
        if (check(TokenType::Question)){
            Token qTok = current();
            advance();
            AstNodePtr thenExpr = parseExpression();
            eat(TokenType::Colon);
            AstNodePtr elseExpr = parseExpression();
            auto tn = std::make_shared<TernaryNode>(cond, thenExpr, elseExpr);
            tn->srcLine = qTok.line;
            tn->srcCol = qTok.col;
            tn->srcLen = 1;
            return tn;
        }
        return cond;
    }

    AstNodePtr parsePipePipe(){
        AstNodePtr left = parseAmpAmp();
        while (check(TokenType::PipePipe)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseAmpAmp();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseAmpAmp(){
        AstNodePtr left = parsePipe();
        while (check(TokenType::AmpAmp)){
            Token opTok = current();
            advance();
            AstNodePtr right = parsePipe();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parsePipe(){
        AstNodePtr left = parseCaret();
        while (check(TokenType::Pipe)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseCaret();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseCaret(){
        AstNodePtr left = parseAmp();
        while (check(TokenType::Caret)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseAmp();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseAmp(){
        AstNodePtr left = parseComparison();
        while (check(TokenType::Amp)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseComparison();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseComparison(){
        AstNodePtr left = parseShift();
        while (check(TokenType::Less) || check(TokenType::Greater) ||
               check(TokenType::LessEqual) || check(TokenType::GreaterEqual) ||
               check(TokenType::EqualEqual) || check(TokenType::NotEqual) ||
               check(TokenType::KwIs) || check(TokenType::KwIn)){
            Token opTok = current();
            advance();

            if (opTok.type == TokenType::KwIs){
                if (check(TokenType::Null)){
                    advance();
                    left = std::make_shared<IsNullNode>(left);
                } else {
                    std::string typeName = parseTypeName();
                    left = std::make_shared<IsNode>(left, typeName, opTok.line, opTok.col);
                }
            } else {
                AstNodePtr right = parseShift();
                left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
            }
        }
        return left;
    }

    AstNodePtr parseEnum(){
        int ln = current().line;
        advance();   // enum

        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected enum name after 'enum'", ln);
        }
        std::string name = advance().value;

        eat(TokenType::LBrace);

        std::vector<EnumMember> members;
        int nextValue = 0;

        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected enum member name", current().line);
            }
            std::string memName = advance().value;

            EnumMember m;
            m.name = memName;
            m.value = nextValue;
            m.hasExplicitValue = false;

            if (match(TokenType::Equal)){
                // ?
                // ?
                bool neg = false;
                if (match(TokenType::Sub)) neg = true;
                if (!check(TokenType::Number)){
                    raise(EX_SYNTAX, "Expected integer value in enum member", current().line);
                }
                Token numTok = advance();
                int val = std::stoi(numTok.value, nullptr, 0);
                if (neg) val = -val;
                m.value = val;
                m.hasExplicitValue = true;
            }

            nextValue = m.value + 1;
            // ??C++ enum ?redeclaration?
            for (const auto& prev : members){
                if (prev.name == m.name){
                    raise(EX_NAME,
                          "enum '" + name + "' already has a member named '" + m.name + "'",
                          current().line);
                }
            }
            members.push_back(m);

            if (!match(TokenType::Comma)) break;
        }

        eat(TokenType::RBrace);
        // enum  ?
        match(TokenType::Semicolon);

        // ??_knownEnums?_knownClasses?
        _knownEnums.insert(name);
        vox_enum_type_names().insert(name);
        for (const auto& m : members){
            _knownEnumMembers[name + "." + m.name] = name;
            // ??
            if (_knownEnumMembers.find(m.name) == _knownEnumMembers.end()){
                _knownEnumMembers[m.name] = name;
            }
        }

        return std::make_shared<EnumNode>(name, members);
    }

    AstNodePtr parseShift(){
        AstNodePtr left = parseAdditive();
        while (check(TokenType::Shl) || check(TokenType::Shr)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseAdditive();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseAdditive(){
        AstNodePtr left = parseMultiplicative();
        while (check(TokenType::Plus) || check(TokenType::Sub)){
            Token opTok = current();        // ??Token
            advance();
            AstNodePtr right = parseMultiplicative();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseMultiplicative(){
        AstNodePtr left = parseUnary();
        while (check(TokenType::Mul) || check(TokenType::Div) || check(TokenType::Mod)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseUnary();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseUnary(){
        // `ref expr` outside a call argument: address-of expression producing Point<T>.
        if (check(TokenType::KwRef)) {
            const int refLine = current().line;
            const int refCol = current().col;
            advance();
            AstNodePtr e = parsePostfix(parsePrimary());
            bool isLValue =
                std::dynamic_pointer_cast<VariableNode>(e)    ||
                std::dynamic_pointer_cast<MemberAccessNode>(e)||
                std::dynamic_pointer_cast<IndexNode>(e)       ||
                std::dynamic_pointer_cast<SelfNode>(e);
            if (!isLValue){
                throwAtPos(EX_TYPE,
                    "ref must point to an lvalue (variable, member, index, or self)",
                    refLine, refCol, 3);
            }
            auto refNode = std::make_shared<RefArgNode>(e);
            refNode->srcLine = refLine;
            refNode->srcCol = refCol;
            refNode->srcLen = 3; // "ref"
            std::string tname;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(e)){
                tname = lookupVarType(v->name);
                if (tname.empty() || tname == "?"){
                    auto it = _parseVarTypes.find(v->name);
                    if (it != _parseVarTypes.end()) tname = it->second;
                }
            } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(e)){
                auto cit = _classFieldTypes.find(_currentClassName);
                if (cit != _classFieldTypes.end()){
                    auto fit = cit->second.find(m->member);
                    if (fit != cit->second.end()) tname = fit->second;
                }
                if (tname.empty()) tname = m->objectType;
            }
            if (!tname.empty() && tname != "?" && tname.back() == '?'){
                refNode->targetIsOptional = true;
            }
            return refNode;
        }

        // ??await
        if (check(TokenType::KwAwait)) {
            int ln = current().line;
            if (!_inAsyncContext) {
                raise(EX_SYNTAX, 
                      "'await' can only be used inside an 'async' function.\n"
                      "  (hint: use '.get()' to block, or '.then()' to register a callback)", 
                      ln);
            }
            advance();
            AstNodePtr expr = parseUnary();
            return std::make_shared<AwaitNode>(expr, ln);
        }

        if (check(TokenType::Bang) || check(TokenType::Tilde) ||
            check(TokenType::Sub) || check(TokenType::Plus)){
            TokenType op = current().type;
            int opLine = current().line;
            advance();
            AstNodePtr operand = parseUnary();
            return std::make_shared<UnaryNode>(op, operand, opLine);
        }
        return parsePostfix(parsePrimary());
    }

    void registerTopLevelVariable(const std::shared_ptr<VariableDeclNode>& variable) {
        if (!variable) return;

        variable->isGlobal = true;

        // ???
        //   `window/_init_.v` ?`const int MOUSE_LEFT = 1;` ?
        //   vox_mod_Code_window1|1?v ?`using Code.window.*;` ?
        //   ???typeCheck ?NameException?
        if (!_moduleKey.empty()) {
            for (const auto& name : variable->names) {
                _moduleVarOwners[name].insert(_moduleKey);
            }
        }

        // ?vox_g_?
        // ?Parser ?ParserE?namespace?
        if (!_isTopLevel) return;

        for (const auto& name : variable->names) {
            _globalVarNames.insert(name);
        }
    }

    // ??VariableNodebkAE?foreach ?needsDeref
    bool isNameInActiveScope(const std::string& name) const {
        for (auto it = _scopeVarStack.rbegin();
             it != _scopeVarStack.rend();
             ++it) {
            for (const auto& localName : *it) {
                if (localName == name) {
                    return true;
                }
            }
        }

        return false;
    }

    std::shared_ptr<VariableNode> makeVariableNode(const std::string& name, int line, int col = 0) {
        auto variable = std::make_shared<VariableNode>(name, line);
        variable->col = col;

        if (_optionalLoopVars.count(name) > 0) {
            variable->needsDeref = true;
            variable->isOptionalLoopVar = true;
        }

        // ?
        // ?vox_g_name?
        //
        // ?
        //     void update(Canvas canvas, double dt)
        // ?canvas / dt 1?vox_g_canvas / vox_g_dt?
        if (_globalVarNames.count(name) > 0 &&
            !isNameInActiveScope(name)) {
            variable->isGlobal = true;
            variable->isGlobalTopLevel = (_isTopLevel && _nsDepth == 0);
        }

        return variable;
    }

    static std::string unwrapReactive(const std::string& t) {
        if (t.rfind("Reactive<", 0) == 0 && t.back() == '>') {
            return t.substr(9, t.size() - 10);
        }
        return t;
    }

    AstNodePtr parsePostfix(AstNodePtr node){
        while (true){   
            if (check(TokenType::LParen)){
                int callLine = current().line;
                int callCol  = current().col;   // ?CallNode ?

                // ??ClassName(...) ?
                bool isCtorCall = false;
                std::string clsName;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                    bool isLocal = false;
                    for (auto it = _scopeVarStack.rbegin(); it != _scopeVarStack.rend(); ++it){
                        for (const auto& n : *it){
                            if (n == v->name){ isLocal = true; break; }
                        }
                        if (isLocal) break;
                    }

                    if (!isLocal && _knownClasses.count(v->name) > 0 &&
                        _voxFunctionNames.count(v->name) == 0 &&
                        _functionSignatures.count(v->name) == 0) {
                        warn(current().line,
                             "Instantiating class '" + v->name +
                             "' without 'new'. Use 'new " +
                             v->name + "(...)' instead.",
                             v->col,
                             static_cast<int>(v->name.size()));

                        isCtorCall = true;
                        auto ns = resolveClassNamespace(v->name, v->line);
                        clsName = (ns.has_value() && !ns->empty()) ? *ns + "::" + v->name : v->name;
                    }
                } else if (auto member = std::dynamic_pointer_cast<MemberAccessNode>(node)) {
                    if (member->namespaceAccess && _knownClasses.count(member->member) > 0) {
                        std::string namespacePath = displayNamespaceName(pathTextOf(member->object));
                        if (namespacePath.empty()) {
                            namespacePath = pathTextOf(member->object);
                        }

                        warn(current().line,
                             "Instantiating class '" + member->member +
                             "' without 'new'. Use 'new " +
                             namespacePath + "." + member->member +
                             "(...)' instead.",
                             member->col,
                             static_cast<int>(member->member.size()));
                    }
                }

                advance();

                // ??NewNode
                if (isCtorCall){
                    std::vector<AstNodePtr> args;
                    if (!check(TokenType::RParen)){
                        do { args.push_back(parseArgument()); } while (match(TokenType::Comma));
                    }
                    eat(TokenType::RParen);
                    node = std::make_shared<NewNode>(clsName, args, callLine);
                    continue;
                }

                // ??
                std::vector<Param> expectedParams;
                bool haveSignature = false;
                
                // ??.onChange ?lambda ?
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)) {
                    if (m->member == "onChange") {
                        std::string varType = "any"; // ?any
                        if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)) {
                            std::string t = lookupVarType(v->name);
                            if (t == "?" && _parseVarTypes.count(v->name)) {
                                t = _parseVarTypes[v->name];
                            }
                            // ??Reactive<T>?T ?lambda ?
                            if (t.rfind("Reactive<", 0) == 0 && t.back() == '>') {
                                t = t.substr(9, t.size() - 10);
                            }
                            if (t != "?") varType = t;
                        }
                        Param p;
                        p.type = "void(" + varType + ")";
                        expectedParams.push_back(p);
                        haveSignature = true; // ??
                    }
                }

                if (!haveSignature) {
                    std::string name = callCalleeName(node);
                    if (!name.empty()){
                        const auto* sigsPtr = findSignatureList(name);
                        if (sigsPtr && !sigsPtr->empty()){
                            std::size_t argCount = 0;
                            std::size_t scan = _pos;
                            int depth = 0;

                            while (scan < _tokens.size()){
                                TokenType t = _tokens[scan].type;

                                if (t == TokenType::END) break;
                                if (t == TokenType::RParen && depth == 0) break;

                                if (t == TokenType::LParen || t == TokenType::LBracket){
                                    depth++;
                                } else if (t == TokenType::RParen || t == TokenType::RBracket){
                                    depth--;
                                } else if (t == TokenType::Comma && depth == 0){
                                    argCount++;
                                }

                                scan++;
                            }

                            if (!check(TokenType::RParen)) argCount++;

                            const std::vector<Param>* best = nullptr;
                            for (const auto& sig : *sigsPtr){
                                if (sig.size() == argCount){
                                    best = &sig;
                                    break;
                                }
                            }

                            if (!best) best = &(*sigsPtr)[0];
                            expectedParams = *best;
                            haveSignature = true;
                        }
                    }
                }

                // ?
                // ?
                if (!haveSignature){
                    if (auto variable = std::dynamic_pointer_cast<VariableNode>(node)){
                        std::string variableType = lookupVarType(variable->name);
                        if (variableType.empty() || variableType == "?"){
                            auto it = _parseVarTypes.find(variable->name);
                            if (it != _parseVarTypes.end()){
                                variableType = it->second;
                            }
                        }

                        std::string returnType;
                        std::vector<std::string> parameterTypes;
                        if (splitFunctionType(variableType, returnType, parameterTypes)){
                            for (const auto& parameterType : parameterTypes){
                                Param parameter;
                                parameter.type = parameterType;
                                expectedParams.push_back(std::move(parameter));
                            }
                            haveSignature = true;
                        }
                    }
                }

                std::vector<AstNodePtr> args;
                if (!check(TokenType::RParen)){
                    std::size_t argIdx = 0;
                    do {
                        std::string expect;
                        if (haveSignature && argIdx < expectedParams.size()){
                            expect = expectedParams[argIdx].type;
                        }
                        // ?optional o(string x) ?string? ?
                        //   voxWrapOpt E11?RefArgNode?vox_opt_get_ref 1?
                        args.push_back(voxWrapOpt(parseArgument(expect), expect));
                        argIdx++;
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RParen);

                bool isHasAttrCall = false;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(node);
                    v && v->name == "isHasAttr"){
                    if (args.size() != 2){
                        raise(EX_SYNTAX,
                              "'isHasAttr' expects 2 arguments: isHasAttr(obj, \"attrName\")",
                              callLine);
                    }
                    node = std::make_shared<HasAttrNode>(
                        args[0], args[1], callLine, callCol);
                    isHasAttrCall = true;
                }
                if (!isHasAttrCall) {
                auto callNode = std::make_shared<CallNode>(node, args, callLine, callCol);

                // ?xxx.run(lambda) ??lambda 6211?templateArgs
                if (callNode->templateArgs.empty() && !args.empty()){
                    bool isRun = false;

                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                        const std::string& name = v->name;

                        isRun =
                            name == "run" ||
                            (name.size() >= 5 &&
                             name.compare(name.size() - 5, 5, "::run") == 0) ||
                            (name.size() >= 4 &&
                             name.compare(name.size() - 4, 4, ".run") == 0);
                    } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
                        isRun = m->member == "run";
                    }

                    if (isRun){
                        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(args[0])){
                            if (!lam->returnType.empty() &&
                                lam->returnType != "any"){
                                callNode->templateArgs.push_back(lam->returnType);
                            }
                        }
                    }
                }

                // ??
                {
                    std::string sigName;
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                        sigName = v->name;
                    } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
                        // a.e ??pathTextOf ?a.e"?
                        std::string path = pathTextOf(node);
                        // ?alias
                        auto it = _namespaceAliases.find(path);
                        if (it != _namespaceAliases.end()){
                            sigName = it->second;
                        } else {
                            // ?
                            std::size_t dot = std::string::npos;
                            std::string head = path;
                            while ((dot = head.rfind('.')) != std::string::npos){
                                std::string prefix = head.substr(0, dot);
                                auto pit = _namespaceAliases.find(prefix);
                                if (pit != _namespaceAliases.end()){
                                    sigName = pit->second + "::" +
                                              head.substr(dot + 1);
                                    break;
                                }
                                head = prefix;
                            }
                        }
                    }

                    if (!sigName.empty()){
                        bool found = (_signalSignatures.count(sigName) > 0);
                        // ?"::" ?
                        if (!found){
                            auto nsPos = sigName.rfind("::");
                            if (nsPos != std::string::npos){
                                found = (_signalSignatures.count(sigName.substr(nsPos + 2)) > 0);
                            }
                        }
                        // ??'.' ?'::' ?s.e ?sigName ?"s.e"?
                        if (!found && sigName.find('.') != std::string::npos){
                            std::string fullNs;
                            for (char c : sigName){
                                if (c == '.') fullNs += "::";
                                else          fullNs += c;
                            }
                            found = (_signalSignatures.count(fullNs) > 0);
                        }
                        if (found){
                            callNode->isSignalCall = true;
                        }
                    }
                }

                node = callNode;
                }
            } else if (check(TokenType::Less)){
                // ???token"?"
                //   ?`while (i < n)` ?
                std::size_t save = _pos;  // ??
                std::size_t i = 1;
                int depth = 1;
                bool ok = true;
                while (_pos + i < _tokens.size() && depth > 0){
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::Less) depth++;
                    else if (t == TokenType::Greater) depth--;
                    else if (t == TokenType::Shr) depth -= 2;
                    else if (t == TokenType::END) { ok = false; break; }
                    else if (t == TokenType::Identifier
                            || t == TokenType::Dot
                            || t == TokenType::Comma
                            || t == TokenType::LBracket
                            || t == TokenType::RBracket
                            || t == TokenType::Amp
                            || isTypeKeyword(t)
                            || isContainerStart(t)){
                        // ?token ??
                    } else {
                        // ?token?` `;` `{` `=` ??
                        ok = false;
                        break;
                    }
                    i++;
                }
                if (ok && depth == 0 && _pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::LParen){
                    // o<T, U>(...)
                    int callLine = current().line;
                    int callCol  = current().col;
                    std::vector<std::string> tArgs;
                    advance();   // <
                    tArgs.push_back(parseTypeName());
                    while (match(TokenType::Comma)){
                        tArgs.push_back(parseTypeName());
                    }
                    eatGreater();   // >
                    eat(TokenType::LParen);
                    std::vector<AstNodePtr> args;
                    if (!check(TokenType::RParen)){
                        do { args.push_back(parseArgument()); } while (match(TokenType::Comma));
                    }
                    eat(TokenType::RParen);
                    node = std::make_shared<CallNode>(node, args, callLine, callCol, tArgs);
                } else {
                    _pos = save;
                    break;   // ?
                }
            } else if (match(TokenType::Dot)){
                if (!check(TokenType::Identifier) && !check(TokenType::KwAwait) &&
                    !check(TokenType::KwAny)){
                    raise(EX_SYNTAX, "Expected identifier after '.'", current().line);
                }
                Token memberTok = advance();
                // ?member ?'(' ??/ ?ns.parse(...)?
                //   ??.EnumName.parse(...)?
                bool memberFollowedByLParen = check(TokenType::LParen);

                // ??"window" + "." + "ui" = "window.ui"
                std::string joinedPath = pathTextOf(node);
                // ?17?`Random random = ...` + `using Code.random.*;`?
                bool pathShadowedByGlobal = _globalVarNames.count(joinedPath) > 0;
                if (!joinedPath.empty() && !pathShadowedByGlobal){
                    std::string candidate = joinedPath + "." + memberTok.value;
                    auto aliasIt = _namespaceAliases.find(candidate);
                    if (aliasIt != _namespaceAliases.end()){
                        node = makeVariableNode(aliasIt->second, memberTok.line);
                        continue;   // ?.Xxx ?
                    }
                }

                // ????
                bool nsAccess = false;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                    // ??
                    //   ?/ ?
                    bool isLocal = false;
                    for (auto it = _scopeVarStack.rbegin(); it != _scopeVarStack.rend(); ++it){
                        for (const auto& n : *it){
                            if (n == v->name){ isLocal = true; break; }
                        }
                        if (isLocal) break;
                    }


                    // ??
                    //   `Random random = ...` + `using Code.random.*;` ?`random.range(...)`?
                    bool isGlobalVar = _globalVarNames.count(v->name) > 0;

                    if (!isLocal && !isGlobalVar){
                        // ??
                        auto ait = _ambiguousAliases.find(v->name);
                        if (ait != _ambiguousAliases.end()){
                            std::string alts;
                            for (const auto& cand : ait->second){
                                if (!alts.empty()) alts += " / ";
                                alts += displayNamespaceName(cand);
                            }
                            raise(EX_NAME,
                                "'" + v->name + "' is ambiguous -candidates: " + alts + ".\n"
                                "  (hint: use the fully-qualified name, e.g. 'window.ui."
                                + memberTok.value + "' or 'extension.ui." + memberTok.value + "')",
                                memberTok.line);
                        }

                        // 1) ?xml_mod_Code_xml?
                        auto it = _namespaceAliases.find(v->name);
                        if (it != _namespaceAliases.end()){
                            v->name = it->second;
                            nsAccess = true;
                        }
                        // 2) ?vox_mod_math?
                        else if (_knownNamespaces.count(v->name) > 0){
                            nsAccess = true;
                        }
                        // 3) ???namespace ?XmlNode ?vox_mod_Code_xml::XmlNode?
                        else if (_knownClasses.count(v->name) > 0){
                            auto cit = _classToNamespace.find(v->name);
                            if (cit != _classToNamespace.end()){
                                const auto& namespaces = cit->second;
                                if (namespaces.count("")){
                                    // 
                                } else if (namespaces.size() == 1){
                                    v->name = *namespaces.begin() + "::" + v->name;
                                } else {
                                    std::string alts;
                                    for (const auto& ns : namespaces){
                                        if (!alts.empty()) alts += ", ";
                                        alts += displayTypeName(ns) + "." + v->name;
                                    }
                                    raise(EX_NAME,
                                        "'" + v->name + "' is ambiguous -candidates: " + alts,
                                        v->line);
                                }
                            }
                            nsAccess = true;
                        }
                        // 4) ?
                        else if (_knownEnums.count(v->name) > 0){
                            // ?1?namespace 17114?v->name ?ns ?
                            //   ?C++ ?MyEnum::Red ?vox_mod_xxx::MyEnum::Red?
                            //   ??MyEnum"?C++ ?
                            auto cit = _classToNamespace.find(v->name);
                            if (cit != _classToNamespace.end()
                                && !cit->second.empty()
                                && cit->second.size() == 1){
                                v->name = *cit->second.begin() + "::" + v->name;
                            }
                            nsAccess = true;
                        }
                    }
                } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
                    if (m->namespaceAccess){
                        // A) ???/ ?
                        if (!m->member.empty() &&
                            std::isupper(static_cast<unsigned char>(m->member[0]))){
                            // RAY / MAX_SIZE?
                            // ?vcolor.GRAY.r ?GRAY::r
                            bool isType = _knownClasses.count(m->member) > 0 ||
                                          _knownInterfaces.count(m->member) > 0 ||
                                          _knownEnums.count(m->member) > 0 ||
                                          _knownExceptions.count(m->member) > 0 ||
                                          _classToNamespace.count(m->member) > 0;
                            if (isType) nsAccess = true;
                        }
                        // B) ?
                        else if (!m->member.empty()){
                            // B1) ?namespace ?/ ?
                            if (_knownNamespaces.count(m->member) > 0){
                                nsAccess = true;
                            } else {
                                std::string pref = m->member + "::";
                                for (const auto& k : _knownNamespaces){
                                    if (k.compare(0, pref.size(), pref) == 0){
                                        nsAccess = true;
                                        break;
                                    }
                                }
                            }
                            // B2) ??object ?namespace ?s2.x ?x?
                            if (!nsAccess){
                                std::string raw = pathTextOf(m->object);
                                std::string nsPath;
                                for (char c : raw){
                                    if (c == '.') nsPath += "::";
                                    else          nsPath += c;
                                }
                                auto memberExists = [&](const std::string& key) -> bool {
                                    auto it = _namespaceMembers.find(key);
                                    return it != _namespaceMembers.end() &&
                                           it->second.count(m->member) > 0;
                                };
                                if (memberExists(nsPath)){
                                    nsAccess = true;
                                } else {
                                    std::string shortNs;
                                    auto pos = nsPath.rfind("::");
                                    if (pos != std::string::npos) shortNs = nsPath.substr(pos + 2);
                                    else                          shortNs = nsPath;
                                    if (memberExists(shortNs)) nsAccess = true;
                                }
                            }
                        }
                    }
                }
                // ??namespace.MEMBER ?MEMBER ?enum ?
                //   ?namespace.EnumName.MEMBER
                //   ??MEMBER ?'(' ???ns.MEMBER(...) ??
                //     ?ns.EnumName.MEMBER?
                bool allowEnumUpgrade = nsAccess && !memberFollowedByLParen;
                if (allowEnumUpgrade){
                    bool nodeIsEnum = false;
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)) {
                        // ?x_mod_X::EnumName?
                        //   1?Enum.MEMBER 0411?Enum.Enum.MEMBER?
                        std::string vn = v->name;
                        auto vp = vn.rfind("::");
                        if (vp != std::string::npos) vn = vn.substr(vp + 2);
                        if (_knownEnums.count(vn)) nodeIsEnum = true;
                    }
                    auto eit = _knownEnumMembers.find(memberTok.value);
                    if (!nodeIsEnum && eit != _knownEnumMembers.end()
                        && _knownEnums.count(eit->second) > 0){   // ??
                        std::string enumName = eit->second;
                        if (enumName.find('.') == std::string::npos){
                            auto inner = std::make_shared<MemberAccessNode>(
                                node, enumName, true, memberTok.line, memberTok.col);
                            node = std::make_shared<MemberAccessNode>(
                                inner, memberTok.value, false,
                                memberTok.line, memberTok.col);
                            continue;
                        }
                    }
                }

                // ?EnumName.Member ?Vox ?g++
                {
                    std::string en;
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                        std::string vn = v->name;
                        auto vp = vn.rfind("::");
                        if (vp != std::string::npos) vn = vn.substr(vp + 2);
                        if (_knownEnums.count(vn) > 0 &&
                            _parseVarTypes.count(vn) == 0 &&
                            !v->isGlobal){
                            en = vn;
                        }
                    } else if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(node)){
                        if (_knownEnums.count(ma->member) > 0) en = ma->member;
                    }
                    if (!en.empty() && _knownEnumMembers.count(en + "." + memberTok.value) == 0){
                        raise(EX_NAME,
                              "enum '" + en + "' has no member '" + memberTok.value + "'",
                              memberTok.line);
                    }
                }

                node = std::make_shared<MemberAccessNode>(node, memberTok.value, nsAccess, memberTok.line, memberTok.col);
            } else if (check(TokenType::LBracket)) {
                // ?'[' nce() ?current() ?
                //  current() ?
                Token bracketTok = current();
                std::string indexSource = getLine(bracketTok.line);
                advance();

                int ln = bracketTok.line;
                int col = bracketTok.col;

                AstNodePtr startE = check(TokenType::Colon)
                                ? nullptr
                                : parseExpression();

                if (!check(TokenType::Colon)) {
                    eat(TokenType::RBracket);

                    // ?traceback ?
                    int idxCol = bracketTok.col + 1;
                    int idxLen = startE ? (int)startE->toString().size() : 1;
                    node = std::make_shared<IndexNode>(
                        node,
                        startE,
                        ln,
                        col,
                        _fileName,
                        indexSource,
                        idxCol,
                        idxLen
                    );
                } else {
                    // ??1?string / List / FinalList ??
                    std::string objType = inferTypeExpr(node);
                    std::string base = objType;
                    bool nullable = false;
                    while (!base.empty() && base.back() == '?'){
                        base.pop_back();
                        nullable = true;
                    }
                    if (!base.empty() && base != "?"){
                        std::string shortBase = base;
                        auto lt = shortBase.find('<');
                        if (lt != std::string::npos) shortBase = shortBase.substr(0, lt);
                        auto cc = shortBase.rfind("::");
                        if (cc != std::string::npos) shortBase = shortBase.substr(cc + 2);

                        static const std::set<std::string> kSlicable =
                            { "string", "List", "FinalList" };
                        if (!kSlicable.count(shortBase)){
                            raise(EX_TYPE,
                                  "'[a:b:c]' slicing is only supported on "
                                  "string / List / FinalList, but this is '"
                                  + objType + "'\n"
                                  "  (hint: Dict -d[key]-佹寧绋掔粙鎴濈暦閻斿摜鈻旀い蹇撳鐢绱掓潏鈺佇ラ柡?x[i])",
                                  ln, col, "not sliceable");
                        }
                    }

                    advance();                                   // ?':'
                    AstNodePtr endE = nullptr;
                    if (!check(TokenType::Colon) && !check(TokenType::RBracket))
                        endE = parseExpression();
                    AstNodePtr stepE = nullptr;
                    if (match(TokenType::Colon)){
                        if (!check(TokenType::RBracket)) stepE = parseExpression();
                    }
                    eat(TokenType::RBracket);

                    // ??21{1?:0]` ?0 ???
                    if (auto num = std::dynamic_pointer_cast<NumberNode>(stepE)){
                        if (num->value == 0){
                            raise(EX_VALUE, "slice step cannot be zero", ln, col);
                        }
                    }

                    std::vector<AstNodePtr> args;
                    if (startE || endE || stepE){
                        args.push_back(startE ? startE : std::make_shared<NullNode>());
                        if (endE || stepE)
                            args.push_back(endE ? endE : std::make_shared<NullNode>());
                        if (stepE)
                            args.push_back(stepE);
                    }

                    auto callee = std::make_shared<MemberAccessNode>(node, "slice", false, ln, col);
                    if (nullable) callee->objectNeedsDeref = true;   // ?string? s; s[1:] ?vox_opt_get(s).slice(...)
                    node = std::make_shared<CallNode>(callee, args, ln, col);
                }
            } else if (check(TokenType::PlusPlus) || check(TokenType::SubSub)){
                // ??1111?i++++?
                int opLine = current().line;
                int opCol = current().col;
                bool isDec = check(TokenType::SubSub);
                advance();
                auto incNode = std::make_shared<PostIncrementNode>(node, isDec, opLine);
                incNode->col = opCol;
                node = incNode;
                break;
            } else {
                break;
            }
        }
        return node;
    }

    // ??`(Type name = ...` ?
    //   `(a = 1; a)` ?`=` ?
    bool looksLikeInlineDeclExpr(){
        std::size_t save = _pos;
        bool ok = false;
        try {
            if (check(TokenType::KwConst)) advance();
            parseTypeName();
            if (check(TokenType::Identifier)){
                advance();
                if (check(TokenType::Equal)) ok = true;
            }
        } catch (const CompileError&){
            ok = false;
        }
        _pos = save;
        return ok;
    }

    // ??`(Type a = expr; Type b = expr; resultExpr)`
    //   (Type a = expr, Type b = expr, resultExpr)`
    AstNodePtr parseInlineDeclExpr(){
        int startLine = current().line;
        std::vector<std::shared_ptr<VariableDeclNode>> decls;

        while (true){
            bool isConst = match(TokenType::KwConst);
            int declLine = current().line;
            std::string tn = parseTypeName();

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX,
                      "Expected variable name after type '" + tn + "'",
                      current().line);
            }
            Token nameTok = advance();

            eat(TokenType::Equal);
            AstNodePtr val = parseExpression();

            decls.push_back(std::make_shared<VariableDeclNode>(
                tn,
                std::vector<std::string>{ nameTok.value },
                std::vector<AstNodePtr>{ val },
                isConst, declLine, nameTok.col));

            // ??/ ?';' ?`(b = 10; b)` ?
            //   ?`,` ?
            if (match(TokenType::Semicolon) || match(TokenType::Comma)){
                if (looksLikeInlineDeclExpr()){
                    continue;   // ?
                }
                AstNodePtr result = parseExpression();
                eat(TokenType::RParen);
                return std::make_shared<DeclExprNode>(
                    std::move(decls), result, startLine);
            }
            break;
        }

        raise(EX_SYNTAX,
              "inline declaration in expression must be followed by ';' "
              "and a result expression, e.g. (int b = 10; b)  "
              "(',' is also accepted for compatibility)",
              current().line);
        return nullptr;
    }

    AstNodePtr parseSuperNode(int line){
        std::string base;
        std::vector<std::string> direct;
        auto lit = _classBaseLists.find(_currentClassName);
        if (lit != _classBaseLists.end()) direct = lit->second;
        auto shortName = [](std::string s){
            while (!s.empty() && (s.back() == '?' || s.back() == '&')) s.pop_back();
            auto lt = s.find('<');
            if (lt != std::string::npos) s = s.substr(0, lt);
            auto p = s.rfind("::");
            if (p != std::string::npos) s = s.substr(p + 2);
            auto d = s.rfind('.');
            if (d != std::string::npos) s = s.substr(d + 1);
            return s;
        };
        if (match(TokenType::LParen)) {
            std::string want = parseTypeName();
            eat(TokenType::RParen);
            bool found = false;
            for (const auto& b : direct) {
                if (b == want || shortName(b) == shortName(want)) {
                    base = b;
                    found = true;
                    break;
                }
            }
            if (!found) {
                raise(EX_NAME,
                      "super(" + want + "): '" + want +
                      "' is not a direct base class of '" + _currentClassName + "'",
                      line);
            }
        } else {
            if (direct.size() > 1) {
                raise(EX_SYNTAX,
                      "'super' is ambiguous: class '" + _currentClassName +
                      "' has multiple base classes; use super(BaseName).member",
                      line);
            }
            if (direct.size() == 1) {
                base = direct[0];
            } else {
                auto it = _classBaseMap.find(_currentClassName);
                if (it != _classBaseMap.end()) base = it->second;
            }
            if (base.empty()) {
                raise(EX_SYNTAX,
                      "'super' can only be used inside a class with a base class",
                      line);
            }
        }
        auto sn = std::make_shared<SuperNode>(base);
        if (_inAppendContext) sn->isAppendSuper = true;
        return sn;
    }

    AstNodePtr parsePrimary(){
        std::vector<DeclInfo> decls;
        Token token = current();

        if (token.type == TokenType::Number){
            advance();
            return std::make_shared<NumberNode>(
                std::stoll(token.value, nullptr, 0),
                token.value);                     // ??
        }
        if (token.type == TokenType::FloatLiteral){
            advance();
            std::string s = token.value;
            bool isFloat32 = false;
            if (!s.empty() && (s.back() == 'f' || s.back() == 'F')){
                isFloat32 = true;
                s.pop_back();
            }
            double v = std::stod(s);
            return std::make_shared<FloatNode>(v, isFloat32);
        }
        if (token.type == TokenType::KwDelete){
            advance();
            AstNodePtr target = parsePostfix(parsePrimary());
            return std::make_shared<DeleteNode>(target, token.line, token.col,
                                                (int)token.value.size());
        }
        if (token.type == TokenType::Identifier){
            if ((_knownClasses.count(token.value) > 0 || _knownInterfaces.count(token.value) > 0 || _templateParams.count(token.value) > 0)
                && isLambdaAhead()){
                return parseLambda();
            }

            // ??*?*?
            //   ?
            //     (a) ?'(' ?'.' ????check(...) / foo.bar?
            //     (b) ?/ ?/ ?/ ?/ 
            //     (c) ?/ extern / ?Vox ?
            //     (d) ?
            //     (e) ?t->second ?*?*?_knownEnumMembers
            //         check
            //   ?`check(...)` ?`EnumName.check` ?
            //   "xxx is not defined in namespace yyy"?
            auto eit = _knownEnumMembers.find(token.value);
            bool allowEnumShort = (eit != _knownEnumMembers.end())
                            && (_knownEnums.count(eit->second) > 0)   // (e) ?
                            && (eit->second.find('.') == std::string::npos);
            if (allowEnumShort) {
                // (a) ?'(' ?'.' ??/ ?
                if (peek(1).type == TokenType::LParen ||
                    peek(1).type == TokenType::Dot) {
                    allowEnumShort = false;
                }

                // (b) ?/ ?/ ?/ 
                if (_knownClasses.count(token.value)    > 0) allowEnumShort = false;
                if (_knownInterfaces.count(token.value) > 0) allowEnumShort = false;
                if (_knownEnums.count(token.value)      > 0) allowEnumShort = false;
                if (_knownNamespaces.count(token.value) > 0) allowEnumShort = false;
                if (_templateParams.count(token.value)  > 0) allowEnumShort = false;

                // (c) ?extern / ?Vox ?/ ?
                if (_voxFunctionNames.count(token.value)   > 0) allowEnumShort = false;
                if (_externFunctions.count(token.value)    > 0) allowEnumShort = false;
                if (_functionSignatures.count(token.value) > 0) allowEnumShort = false;

                // (c.5) ?"xxx::name" / "xxx.name"
                if (allowEnumShort) {
                    const std::string& nm = token.value;
                    for (const auto& kv : _functionSignatures) {
                        const std::string& k = kv.first;
                        if (k.size() <= nm.size() + 1) continue;
                        std::size_t pos = k.size() - nm.size();
                        if (k.compare(pos, nm.size(), nm) != 0) continue;
                        if (pos >= 2 && k[pos - 2] == ':' && k[pos - 1] == ':') {
                            allowEnumShort = false; break;
                        }
                        if (k[pos - 1] == '.') {
                            allowEnumShort = false; break;
                        }
                    }
                }

                // (d) 1?
                if (allowEnumShort && _globalVarNames.count(token.value) > 0) {
                    allowEnumShort = false;
                }
            }

            if (allowEnumShort) {
                // ??? ?
                std::string enumShort = eit->second;
                std::string enumFull = enumShort;
                auto ns = resolveClassNamespace(enumShort, token.line);
                if (ns.has_value() && !ns->empty()){
                    enumFull = *ns + "::" + enumShort;
                }
                advance();
                auto enumVar = std::make_shared<VariableNode>(enumFull, token.line, token.col);
                return std::make_shared<MemberAccessNode>(enumVar, token.value, true, token.line, token.col);
            }

            advance();
            if (token.value == "self"){
                if (_currentClassName.empty()){
                    raise(EX_SYNTAX, "'self' can only be used inside a class method", token.line);
                }
                auto sn = std::make_shared<SelfNode>();
                if (_inAppendContext) sn->isAppendSelf = true;
                return sn;
            }
            if (token.value == "other" && _inAppendContext){
                return std::make_shared<OtherNode>();
            }
            if (token.value == "super"){
                return parseSuperNode(token.line);
            }
            return makeVariableNode(token.value, token.line, token.col);
        }
        if (token.type == TokenType::KwSelf){
            advance();
            if (_currentClassName.empty()){
                raise(EX_SYNTAX, "'self' can only be used inside a class method", token.line);
            }
            auto sn = std::make_shared<SelfNode>();
            if (_inAppendContext) sn->isAppendSelf = true;
            return sn;
        }
        if (token.type == TokenType::KwOther){
            advance();
            if (_inAppendContext) return std::make_shared<OtherNode>();
            // `other` is only contextual inside Append methods; elsewhere it
            // is an ordinary identifier / local variable.
            return makeVariableNode("other", token.line, token.col);
        }
        if (token.type == TokenType::KwSuper){
            advance();
            return parseSuperNode(token.line);
        }
        if (token.type == TokenType::KwNew){
            advance(); // new
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected class name after 'new'", current().line);
            }
            Token firstTok = advance();
            
            // ??
            int startCol = firstTok.col;
            int endCol = firstTok.col + (int)firstTok.value.size();
            
            std::string rawPath = firstTok.value;    // ??
            std::string cls = rawPath;

            // Type alias / renamed class (`using Old = Alias;`): construct the
            // canonical underlying class.
            {
                auto ta = _typeAliases.find(cls);
                if (ta != _typeAliases.end()) cls = ta->second;
            }

            // 7417?
            auto it = _namespaceAliases.find(cls);
            if (it != _namespaceAliases.end()){
                cls = it->second;
            }

            // ?S7417?new a.b.C(...)
            while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier){
                advance();  // ?.
                Token seg = advance();
                
                // ??
                endCol = seg.col + (int)seg.value.size(); 

                // ??window" + "." + "ui" = "window.ui"
                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()){
                    cls = aliasIt->second;
                    rawPath = candidate;
                    continue;
                }

                // ?
                cls += "::" + seg.value;
                rawPath = candidate;
            }

            // ??namespace ???
            //   ?parseTypeName ?
            if (cls.find("::") == std::string::npos){
                auto ns = resolveClassNamespace(cls, token.line);
                if (ns.has_value() && !ns->empty()){
                    cls = *ns + "::" + cls;
                }
            }
            
            // ??<T, U, ...>?Java 11?diamond: new Set<>()
            if (check(TokenType::Less)){
                advance();      // <
                cls += "<";
                if (check(TokenType::Greater)) {
                    advance();  // >
                    cls += ">";
                } else {
                    cls += parseTypeName();
                    while (match(TokenType::Comma)){
                        cls += ", " + parseTypeName();
                    }
                    eatGreater();
                    cls += ">";
                }
            }
            
            eat(TokenType::LParen);
            std::vector<AstNodePtr> args;
            if (!check(TokenType::RParen)){
                do { args.push_back(parseArgument()); } while (match(TokenType::Comma));
            }
            eat(TokenType::RParen);
            // ??NewNode ?col ?len
            int totalLen = endCol - startCol;
            return std::make_shared<NewNode>(cls, args, token.line, startCol, totalLen);
        }
        if (token.type == TokenType::KwTypeof){
            advance();
            eat(TokenType::LParen);
            AstNodePtr inner = parseExpression();
            eat(TokenType::RParen);
            return std::make_shared<TypeofNode>(inner);
        }
        if (token.type == TokenType::True){
            advance(); return std::make_shared<BoolNode>(true);
        }
        if (token.type == TokenType::False){
            advance(); return std::make_shared<BoolNode>(false);
        }
        if (token.type == TokenType::Null){
            advance();
            return std::make_shared<NullNode>();
        }
        if (token.type == TokenType::StringLiteral){
            advance();
            std::string v = token.value;
            // ??+ / Python ?
            //    "Hello " "World"  ? "Hello World"
            while (check(TokenType::StringLiteral)){
                v += advance().value;
            }
            return std::make_shared<StringNode>(v);
        }
        if (token.type == TokenType::CharLiteral){
            advance();

            if (token.value.empty()){
                raise(EX_VALUE,
                      "empty char literal -write '\\0' for the null character",
                      token.line, token.col);
            }

            // ??ab' ???
            if (token.value.size() != 1){
                raise(EX_TYPE,
                      "char literal must hold exactly 1 character, but '"
                      + token.value + "' holds "
                      + std::to_string(token.value.size()) + "\n"
                      "  (hint: use a string \"...\", or take its first "
                      "character explicitly with (char)\"...\")",
                      token.line, token.col,
                      "multi-character char literal",
                      (int)token.value.size() + 2);
            }

            return std::make_shared<CharNode>(token.value[0]);
        }

        // ---- ?/ lambda ----
        if (isTypeKeyword(token.type) || isContainerStart(token.type)){
            if (isLambdaAhead()){
                return parseLambda();   // ??lambda
            }

            if (isTypeKeyword(token.type) || isContainerStart(token.type)) {
                if (isTypeKeyword(token.type)) {
                    // int(x) ?
                    std::string typeName = token.value;
                    int ln = token.line;
                    int col = token.col;
                    int len = (int)token.value.size();
                    
                    advance(); // ?int
                    eat(TokenType::LParen); // ?(
                    AstNodePtr inner = parseExpression();
                    AstNodePtr extra = nullptr;
                    if (match(TokenType::Comma)){
                        extra = parseExpression();
                    }
                    eat(TokenType::RParen); // ?)
                    
                    return std::make_shared<CastNode>(typeName, inner, extra, ln, col, len);
                } else {
                    // ?st<int>(...) / int[](...) ?
                    int ln = token.line;
                    int col = token.col;
                    std::string typeName = parseTypeName(true);
                    int len = (int)typeName.size();
                    
                    eat(TokenType::LParen);
                    std::vector<AstNodePtr> args;
                    if (!check(TokenType::RParen)) {
                        do { args.push_back(parseExpression()); } while (match(TokenType::Comma));
                    }
                    eat(TokenType::RParen);
                    
                    AstNodePtr inner = args.empty() ? nullptr : args[0];
                    AstNodePtr extra = args.size() > 1 ? args[1] : nullptr;
                    
                    return std::make_shared<CastNode>(typeName, inner, extra, ln, col, len);
                }
            }
        }

        if (token.type == TokenType::LBracket){
            advance();
            
            // ??
            std::size_t save = _pos;
            int depth = 0;
            bool isComp = false;
            while (!check(TokenType::END)) {
                if (check(TokenType::LParen) || check(TokenType::LBracket) || check(TokenType::LBrace)) depth++;
                else if (check(TokenType::RParen) || check(TokenType::RBracket) || check(TokenType::RBrace)) {
                    if (depth == 0 && check(TokenType::RBracket)) break;
                    depth--;
                }
                else if (check(TokenType::Semicolon) && depth == 0) {
                    isComp = true;
                    break;
                }
                advance();
            }
            _pos = save;

            if (isComp) {
                // ?
                AstNodePtr expr = parseExpression();
                eat(TokenType::Semicolon);

                std::vector<ForeachVar> vars;
                std::vector<DeclInfo> decls;
                std::string lastType;
                
                // E1?
                if (match(TokenType::LParen)) {
                    // ? (int x, y; x in A, y in B)
                    do {
                        std::string type;
                        bool sharedType = (!lastType.empty() && check(TokenType::Identifier) && (peek(1).type == TokenType::Comma || peek(1).type == TokenType::Semicolon));
                        if (sharedType) type = lastType;
                        else type = parseTypeName();
                        
                        if (!check(TokenType::Identifier)) raise(EX_SYNTAX, "Expected var name", current().line);
                        Token nameTok = advance();
                        decls.push_back({type, nameTok.value, nameTok.line, nameTok.col});
                        lastType = type;
                    } while (match(TokenType::Comma));
                    eat(TokenType::Semicolon);
                    
                    do {
                        if (!check(TokenType::Identifier)) raise(EX_SYNTAX, "Expected var name", current().line);
                        Token nameTok = advance();
                        std::string name = nameTok.value;
                        std::string type = "?";
                        for (const auto& d : decls) if (d.name == name) type = d.type;
                        if (match(TokenType::KwIn)) {
                            AstNodePtr iterable = parseExpression();
                            vars.push_back({type, name, iterable});
                        } else if (match(TokenType::Equal)) {
                            AstNodePtr value = parseExpression();
                            ForeachVar fv;
                            fv.type = type; fv.name = name; fv.assignValue = value;
                            fv.isAssignment = true;
                            fv.line = nameTok.line; fv.col = nameTok.col;
                            fv.len = (int)nameTok.value.size();
                            vars.push_back(std::move(fv));
                        } else {
                            raise(EX_SYNTAX, "Expected 'in' or '='", current().line);
                        }
                    } while (match(TokenType::Comma));
                    
                    eat(TokenType::RParen);
                } else {
                    // ? int x in A, int y in B
                    do {
                        std::string type = parseTypeName();
                        if (!check(TokenType::Identifier)) raise(EX_SYNTAX, "Expected var name", current().line);
                        Token nameTok = advance();
                        if (match(TokenType::KwIn)) {
                            AstNodePtr iterable = parseExpression();
                            vars.push_back({type, nameTok.value, iterable});
                        } else if (match(TokenType::Equal)) {
                            AstNodePtr value = parseExpression();
                            ForeachVar fv;
                            fv.type = type; fv.name = nameTok.value; fv.assignValue = value;
                            fv.isAssignment = true;
                            fv.line = nameTok.line; fv.col = nameTok.col;
                            fv.len = (int)nameTok.value.size();
                            vars.push_back(std::move(fv));
                        } else {
                            raise(EX_SYNTAX, "Expected 'in' or '='", current().line);
                        }
                    } while (match(TokenType::Comma));
                }

                // ?
                AstNodePtr condition = nullptr;
                AstNodePtr whileCond = nullptr;

                // ?
                match(TokenType::Semicolon);

                if (check(TokenType::Identifier) && current().value == "when") {
                    advance();
                    condition = parseExpression();
                    match(TokenType::Semicolon); // ?while
                }

                if (check(TokenType::KwWhile)) {
                    advance();
                    whileCond = parseExpression();
                    match(TokenType::Semicolon); // ?
                }

                // ??when ?while?
                if (check(TokenType::Identifier) && current().value == "when") {
                    Token t = current();
                    throw CompileError(EX_SYNTAX, 
                        "'when' must come before 'while'", 
                        _fileName, getLine(t.line), t.line, t.col, (int)t.value.size(), 
                        "invalid condition order");
                }
                if (check(TokenType::KwWhile)) {
                    Token t = current();
                    throw CompileError(EX_SYNTAX, 
                        "Multiple 'while' conditions are not allowed in list comprehension", 
                        _fileName, getLine(t.line), t.line, t.col, (int)t.value.size(), 
                        "duplicate while");
                }

                eat(TokenType::RBracket);
                // The result expression is parsed before the `in` clauses, so
                // resolveCalls (which fills constructor default arguments)
                // runs before typeCheck.  Publish the comprehension variable
                // types now so `new File(img)` sees img: string and receives
                // File's default `useExecutionDir=false` argument.
                for (const auto& v : vars) _parseVarTypes[v.name] = v.type;
                return std::make_shared<ListCompNode>(expr, vars, condition, whileCond);
            }

            // ?
            std::vector<AstNodePtr> items;
            if (!check(TokenType::RBracket)){
                do { items.push_back(parseExpression()); } while (match(TokenType::Comma));
            }
            eat(TokenType::RBracket);
            return std::make_shared<ListLiteralNode>(items);
        }

        if (token.type == TokenType::LBrace){
            advance();
            std::vector<AstNodePtr> keys, values;
            std::vector<int> kLines, kCols, kLens;
            if (!check(TokenType::RBrace)){
                do {
                    Token keyTok = current();
                    int kline = keyTok.line;
                    int kcol = keyTok.col;
                    AstNodePtr keyExpr = parseExpression();
                    int klen = std::max(1, current().col - kcol);
                    kLines.push_back(kline);
                    kCols.push_back(kcol);
                    kLens.push_back(klen);
                    keys.push_back(keyExpr);
                    eat(TokenType::Colon);
                    values.push_back(parseExpression());
                } while (match(TokenType::Comma));
            }
            eat(TokenType::RBrace);
            auto dictNode = std::make_shared<DictLiteralNode>(keys, values);
            dictNode->keyLines = std::move(kLines);
            dictNode->keyCols = std::move(kCols);
            dictNode->keyLens = std::move(kLens);
            return dictNode;
        }

        if (token.type == TokenType::LParen){
            // ?int a = 12; a = 50; a * a)
            bool hasSemi = false;
            int d = 0;
            for (std::size_t j = _pos + 1; j < _tokens.size(); ++j) {
                auto tt = _tokens[j].type;
                if (tt == TokenType::LParen || tt == TokenType::LBracket || tt == TokenType::LBrace) ++d;
                else if (tt == TokenType::RParen || tt == TokenType::RBracket || tt == TokenType::RBrace) {
                    if (d == 0) break;
                    --d;
                } else if (tt == TokenType::Semicolon && d == 0) { hasSemi = true; break; }
            }
            if (hasSemi) return parseBlockExpression();
            std::size_t save = _pos;
            advance(); // (
            bool isCast = false;
            std::string targetType;
            
            // --- 1. ?---
            if (isTypeKeyword(current().type) || isContainerStart(current().type) || check(TokenType::Identifier)) {
                std::size_t typeSave = _pos;
                bool ok = true;
                try {
                    // ??true?(slider.getValue()) ?
                    targetType = parseTypeName(true); 
                } catch (const CompileError&) {
                    ok = false;
                }
                if (ok && check(TokenType::RParen)) {
                    bool isBasic = targetType == "int" || targetType == "string" || 
                                   targetType == "bool" || targetType == "char" || 
                                   targetType == "float" || targetType == "double" || 
                                   targetType == "any" || targetType == "void" ||
                                   targetType == "int64" || targetType == "int32" || targetType == "int16" || targetType == "int8" ||
                                   targetType == "uint64" || targetType == "uint32" || targetType == "uint16" || targetType == "uint8" ||
                                   targetType == "byte";
                    bool isContainer = targetType.rfind("List<", 0) == 0 || targetType.rfind("Dict<", 0) == 0 ||
                                       targetType.rfind("FinalList<", 0) == 0 || targetType.rfind("FinalDict<", 0) == 0;
                    
                    if (isBasic || isContainer || targetType.find("::") != std::string::npos ||
                        _knownClasses.count(targetType) || 
                        _knownInterfaces.count(targetType) || 
                        _knownEnums.count(targetType) || 
                        _knownExceptions.count(targetType) ||
                        _templateParams.count(targetType)) {
                        isCast = true;
                    }
                }
            }
            
            // --- 2. ?Cast?CastNode ---
            if (isCast) {
                int castCol = token.col; // token ?'('
                eat(TokenType::RParen);
                int castLen = current().col - castCol; // ?'(' ?')' ?
                if (castLen <= 0) castLen = 1;
                AstNodePtr expr = parsePostfix(parsePrimary());
                return std::make_shared<CastNode>(targetType, expr, nullptr, token.line, castCol, castLen);
            } else {
                // ?Cast?'(' ?
                _pos = save; 
            }
        }

        // --- 3. Cast ?---
        if (token.type == TokenType::LParen){
            advance();   // ?(

            // ?(Type name = expr, result)
            if (looksLikeInlineDeclExpr()){
                return parseInlineDeclExpr();
            }

            // ??assign-expr: (a = 1 ; a) / (a = 1 ; b = 2 ; c) / (a = 1, b)
            if (auto ae = tryParseAssignExpr(true)){
                eat(TokenType::RParen);
                return ae;
            }

            AstNodePtr first = parseExpression();
            if (match(TokenType::Comma)){
                std::vector<AstNodePtr> items { first };
                items.push_back(parseExpression());
                while (match(TokenType::Comma)){
                    items.push_back(parseExpression());
                }
                eat(TokenType::RParen);
                return std::make_shared<TupleNode>(items); // ??ArrayLiteralNode
            }
            eat(TokenType::RParen);
            return first;
        }

        raise(EX_SYNTAX,
              "Expected expression, but encountered '" + tokenTypeName(token.type) + "'",
              token.line);
        return nullptr;
    }

    void checkAccessorConstraintConflict(const std::string& varName,
                                        const std::shared_ptr<VarAccessSpec>& accessor) {
        if (!accessor) return;
        if (!check(TokenType::ArrowRight)) return;
        Token arrowTok = current();
        throwAtPos(EX_TYPE,
            "variable '" + varName + "' cannot combine read/write accessors with a constraint ('->'): "
            "the accessor write conflicts with the constraint expression",
            arrowTok.line, arrowTok.col, 2);
    }

    std::shared_ptr<VarAccessSpec> parseAccessorSpec(const std::string& typeName, const std::string& varName){
        auto spec = std::make_shared<VarAccessSpec>();
        spec->read = false;
        spec->write = false;
        bool sawRead = false, sawWrite = false;
        while (true) {
            if (!check(TokenType::Identifier)) {
                raise(EX_SYNTAX, "Expected 'read' or 'write' in variable accessor list", current().line);
            }
            Token p = advance();
            const bool isRead = (p.value == "read");
            const bool isWrite = (p.value == "write");
            if (!isRead && !isWrite) {
                throwAtPos(EX_SYNTAX,
                    "variable accessor must be 'read' or 'write', got '" + p.value + "'",
                    p.line, p.col, (int)p.value.size());
            }
            if ((isRead && sawRead) || (isWrite && sawWrite)) {
                throwAtPos(EX_NAME,
                    "duplicate '" + p.value + "' accessor for variable '" + varName + "'",
                    p.line, p.col, (int)p.value.size());
            }
            if (isRead) { sawRead = true; spec->read = true; spec->readLine = p.line; spec->readCol = p.col; }
            else { sawWrite = true; spec->write = true; spec->writeLine = p.line; spec->writeCol = p.col; }

            if (check(TokenType::LBrace)) {
                auto body = std::make_shared<BlockNode>();
                std::string oldVarType;
                bool hadVarType = false;
                auto vit = _parseVarTypes.find(varName);
                if (vit != _parseVarTypes.end()) { oldVarType = vit->second; hadVarType = true; }
                _parseVarTypes[varName] = typeName;
                std::string oldValueType;
                bool hadValueType = false;
                if (isWrite) {
                    auto vv = _parseVarTypes.find("value");
                    if (vv != _parseVarTypes.end()) { oldValueType = vv->second; hadValueType = true; }
                    _parseVarTypes["value"] = typeName;
                }
                bool oldAllowSemi = _allowOmittedSemicolonBeforeRBrace;
                _allowOmittedSemicolonBeforeRBrace = true;
                std::string oldFnReturn = _currentFnReturnType;
                _currentFnReturnType = isRead ? typeName : "void";
                parseBlockOrStatementInto(body);
                _currentFnReturnType = oldFnReturn;
                _allowOmittedSemicolonBeforeRBrace = oldAllowSemi;
                if (isWrite) {
                    if (hadValueType) _parseVarTypes["value"] = oldValueType;
                    else _parseVarTypes.erase("value");
                }
                if (hadVarType) _parseVarTypes[varName] = oldVarType;
                else _parseVarTypes.erase(varName);
                if (isRead) spec->readBody = body;
                else spec->writeBody = body;
            }

            if (check(TokenType::Comma) && peek(1).type == TokenType::Identifier &&
                (peek(1).value == "read" || peek(1).value == "write")) {
                advance();
                continue;
            }
            break;
        }
        if (!spec->read && !spec->write) {
            throwAtLine(EX_SYNTAX, "variable accessor list must contain 'read' or 'write'", current().line);
        }
        return spec;
    }

    AstNodePtr parseDeclarationBody(bool isConst){
        bool isPriv = takePrivateFlag();
        // ??weak ?
        bool isVarWeak = false;
        if (match(TokenType::KwWeak)) {
            isVarWeak = true;
        }

        std::string typeName = parseTypeName();
        // ??weak?
        if (isVarWeak) {
            std::string shortRaw = typeName;
            auto p = shortRaw.rfind("::");
            if (p != std::string::npos) shortRaw = shortRaw.substr(p + 2);

            vox_shared_types().insert(typeName);
            vox_shared_types().insert(shortRaw);

            typeName = "weak " + typeName;
        }


        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected identifier after type", current().line);
        }
        Token nameTok = advance();
        std::vector<std::string> names { nameTok.value };
        std::vector<AstNodePtr> values;
        std::vector<std::shared_ptr<VarAccessSpec>> accessors;
        std::shared_ptr<VarAccessSpec> firstAccessor;
        if (match(TokenType::Colon)) firstAccessor = parseAccessorSpec(typeName, nameTok.value);
        accessors.push_back(firstAccessor);

        // ??
        checkAccessorConstraintConflict(nameTok.value, firstAccessor);
        if (match(TokenType::ArrowRight)){
            ConstraintSet c = parseConstraint();
            registerConstraint(nameTok.value, c);
        }

        if (match(TokenType::Equal)){
            values.push_back(
                voxWrapOpt(
                    parseInitializerExpr(typeName),
                    typeName
                )
            );
        } else {
            values.push_back(defaultValue(typeName));
        }
        while (match(TokenType::Comma)){
            Token n = advance();
            names.push_back(n.value);
            std::shared_ptr<VarAccessSpec> accessor;
            if (match(TokenType::Colon)) accessor = parseAccessorSpec(typeName, n.value);
            accessors.push_back(accessor);
            checkAccessorConstraintConflict(n.value, accessor);
            if (match(TokenType::ArrowRight)){
                ConstraintSet c = parseConstraint();
                registerConstraint(n.value, c);
            }
            if (match(TokenType::Equal)){
                values.push_back(voxWrapOpt(parseInitializerExpr(typeName), typeName));
            } else {
                values.push_back(defaultValue(typeName));
            }
        }
        auto var = std::make_shared<VariableDeclNode>(typeName, names, values, isConst, nameTok.line);
        var->accessors = accessors;
        var->sourceFile = _fileName;
        var->sourceLine = getLine(nameTok.line);
        {
            std::string srcLine = var->sourceLine;
            auto eq = srcLine.find('=');
            if (eq != std::string::npos) {
                std::size_t b = eq + 1;
                while (b < srcLine.size() && (srcLine[b] == ' ' || srcLine[b] == '\t')) ++b;
                std::size_t e = srcLine.size();
                while (e > b && (srcLine[e - 1] == ';' || srcLine[e - 1] == ' ' || srcLine[e - 1] == '\t')) --e;
                if (e > b) { var->initCol = (int)b; var->initLen = (int)(e - b); }
            }
        }
        var->isPrivate = isPriv;
        if (isPriv) {
            for (const auto& n : names) _privateGlobals.insert(n);
        }
        return var;
    }

    AstNodePtr parseSimpleStatement(){
        int srcLine = current().line;
        AstNodePtr expr = parseExpression();

        // x--
        if (match(TokenType::SubSub)){
            AstNodePtr sum = std::make_shared<BinaryNode>(expr, TokenType::Sub,
                std::make_shared<NumberNode>(1), srcLine, _lastToken.col);
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                return std::make_shared<AssignmentNode>(v->name, sum, srcLine);
            }
            return std::make_shared<AssignmentNode>(expr, sum, srcLine);
        }

        // x = ...
        if (match(TokenType::Equal)){
            AstNodePtr v = parseExpression();
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                return std::make_shared<AssignmentNode>(var->name, v, srcLine);
            }
            return std::make_shared<AssignmentNode>(expr, v, srcLine);
        }

        // x += ...
        if (match(TokenType::PlusEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "+=";
            return node;
        }

        // x -= ...
        if (match(TokenType::SubEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "-=";
            return node;
        }

        // ?x *= ...
        if (match(TokenType::MulEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "*=";
            return node;
        }

        // ?x /= ...
        if (match(TokenType::DivEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "/=";
            return node;
        }

        // ?x %= ...
        if (match(TokenType::ModEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "%=";
            return node;
        }

        return std::make_shared<ExpressionStatementNode>(expr);
    }

    // ---------------- ?----------------
    AstNodePtr parseExpressionStatement(){
        int line = current().line;

        AstNodePtr expr = parseExpression();

        if (match(TokenType::SubSub)){
            eat(TokenType::Semicolon);
            AstNodePtr sum = std::make_shared<BinaryNode>(expr, TokenType::Sub,
                std::make_shared<NumberNode>(1), line);
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                return makeAssign(v->name, sum, line);
            }
            return std::make_shared<AssignmentNode>(expr, sum, line);
        }
        if (match(TokenType::Equal)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                return makeAssign(v->name, value, line);
            }
            return std::make_shared<AssignmentNode>(expr, value, line);
        }
        if (match(TokenType::PlusEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "+=";
            return node;
        }
        if (match(TokenType::SubEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "-=";
            return node;
        }
        // ?*= /= %=
        if (match(TokenType::MulEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "*=";
            return node;
        }
        if (match(TokenType::DivEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "/=";
            return node;
        }
        if (match(TokenType::ModEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "%=";
            return node;
        }
        if (match(TokenType::Semicolon)){
            auto node = std::make_shared<ExpressionStatementNode>(expr);
            if (std::dynamic_pointer_cast<CallNode>(expr)){
                std::string srcLine = getLine(line);
                int startCol = 0;
                while (startCol < (int)srcLine.size() &&
                       (srcLine[startCol] == ' ' || srcLine[startCol] == '\t')){
                    startCol++;
                }
                int semiPos = (int)srcLine.find(';', startCol);
                if (semiPos < 0) semiPos = (int)srcLine.size();

                node->hasTrace = true;
                node->traceFile = _fileName;
                node->traceSrcLine = srcLine;
                node->traceLine = line;
                node->traceColStart = startCol;
                node->traceColLen = semiPos - startCol;
            }
            return node;
        }

        std::string hint;
        int caretCol = -1;

        if (current().type == TokenType::END ||
            current().type == TokenType::RBrace ||
            current().type == TokenType::Using ||
            current().type == TokenType::KwClass ||
            current().type == TokenType::KwStruct ||
            current().type == TokenType::KwEnum ||
            // ????
            current().type == TokenType::KwReturn ||
            current().type == TokenType::KwIf ||
            current().type == TokenType::KwFor ||
            current().type == TokenType::KwWhile ||
            current().type == TokenType::KwDo ||
            current().type == TokenType::KwForeach ||
            current().type == TokenType::KwBreak ||
            current().type == TokenType::KwContinue ||
            current().type == TokenType::KwTry ||
            current().type == TokenType::KwSwitch ||
            current().type == TokenType::KwWith ||
            current().type == TokenType::KwRaise ||
            // A top-level/function-local `Identifier` here can be the callee
            // of the statement on the next line; classify it as a missing
            // semicolon before startsDeclaration() can misread it as a type.
            current().type == TokenType::Identifier ||
            // ??/ ?
            isTypeKeyword(current().type) ||
            isContainerStart(current().type)){
            hint = "did you forget a ';' at the end of the previous line?";
            caretCol = _lastToken.col + (int)_lastToken.value.size();
        }

        if (caretCol >= 0){
            raise(EX_SYNTAX,
                "Expected ';' at the end of this statement, but encountered '"
                + tokenTypeName(current().type) + "'\n  (hint: " + hint + ")",
                _lastToken.line, caretCol, "expected ';' here");
        } else {
            raise(EX_SYNTAX,
                "Expected ';' at the end of this statement, but encountered '"
                + tokenTypeName(current().type) + "'",
                _lastToken.line);
        }
    }

    // ??template <typename T, typename U> ?
    std::vector<std::string> parseTemplatePrefix(){
        std::vector<std::string> params;
        if (!check(TokenType::KwTemplate)) return params;

        advance();                      // template
        eat(TokenType::Less);           // <

        while (true){
            if (!check(TokenType::KwTypename)){
                raise(EX_SYNTAX,
                      "Expected 'typename' in template parameter list",
                      current().line);
            }
            advance();

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX,
                      "Expected template parameter name",
                      current().line);
            }
            params.push_back(advance().value);

            if (!match(TokenType::Comma)) break;
        }
        eatGreater();                   // > ?>> ?
        return params;
    }

    // ---------------- A?----------------
    AstNodePtr parseDeclaration(){
        bool isConst = match(TokenType::KwConst);

        bool isAsync = false;
        if (check(TokenType::KwAsync)) {
            advance();
            isAsync = true;
        }

        std::string typeName = parseTypeName();

        if (isAsync) {
            typeName = "Task<" + typeName + ">";
        }

        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX,
                "Expected identifier after type '" + typeName + "'",
                current().line);
        }

        Token nameTok = advance();
        std::string name = nameTok.value;

        // ?
        // ?
        //     int add(int a) { ... }
        //
        // ?
        //     any(int) makeCounter() { ... }
        //
        // 
        //     any(int) c1 = makeCounter();
        if (check(TokenType::LParen)){
            if (isConst) {
                raise(EX_TYPE, "Function cannot be const", nameTok.line);
            }



            return parseFunctionDeclaration(typeName, name);
        }

        return parseVariableDeclaration(typeName, name, isConst);
    }

    // ============ ?============

    ConstraintSet parseConstraint(){
        ConstraintSet set;

        // 1A[args] & B[args] & ...
        while (true){
            const int cLine = current().line;
            const int cCol  = current().col;

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected constraint class name after '->'", cLine);
            }

            // ??parseTypeName ?+ ?
            //   1) ?     edit ?vox_mod_Code_edit
            //   2) ?     window.ui.X
            //   3) ?     window.ui / extension.ui 1717???
            //   4) a.b.C ?a ???
            //      7?"edit::Literal" ?g++?
            //   5) ?ns ?.* ??
            //   6) ?ns ?
            //   stopAtLParen = true?
            std::string cls = parseTypeName(true);

            // ??/ ?
            //   ?<Class>(<?, <?..>) ?C++ ?
            //   ?g++ ?"has not been declared" Vox ?
            {
                std::string base = cls;
                auto lt = base.find('<');
                if (lt != std::string::npos) base = base.substr(0, lt);
                while (!base.empty() && (base.back() == '?' || base.back() == '&')){
                    base.pop_back();
                }
                std::string shortBase = base;
                auto pc = shortBase.rfind("::");
                if (pc != std::string::npos) shortBase = shortBase.substr(pc + 2);

                const bool known =
                       _knownClasses.count(base)    || _knownClasses.count(shortBase) ||
                       _knownInterfaces.count(base) || _knownInterfaces.count(shortBase) ||
                       _templateParams.count(base)  || _templateParams.count(shortBase);
                if (!known){
                    raise(EX_NAME,
                          "constraint target '" + cls + "' is not a known class or interface\n"
                          "  (hint: 'using Code.edit;' lets you write 'edit.Literal[...]'; "
                          "'using Code.edit.*;' lets you write 'Literal[...]')",
                          cLine, cCol, "unknown constraint class", (int)cls.size());
                }
            }

            // ?[args] ?
            std::vector<AstNodePtr> args;
            if (match(TokenType::LBracket)){
                if (!check(TokenType::RBracket)){
                    do {
                        args.push_back(parseExpression());
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RBracket);
            }

            Constraint c;
            c.className = cls;
            c.args = std::move(args);
            set.items.push_back(std::move(c));

            // ??& ?
            if (!match(TokenType::Amp)) break;
        }
        return set;
    }

    void registerConstraint(const std::string& name, const ConstraintSet& c){
        if (!_constraintStack.empty()){
            _constraintStack.back()[name] = c;
        }
    }

    std::optional<ConstraintSet> findConstraint(const std::string& name) const {
        for (auto it = _constraintStack.rbegin(); it != _constraintStack.rend(); ++it){
            auto f = it->find(name);
            if (f != it->end()) return f->second;
        }
        return std::nullopt;
    }

    std::shared_ptr<AssignmentNode> makeAssign(const std::string& name,
                                                AstNodePtr value, int line){
        // ?optional ring? t; string s; s = t;  ? s = vox::vox_opt_get(t)
        //   ?
        std::string dst = lookupVarType(name);
        if (dst.empty() || dst == "?") {
            auto it = _parseVarTypes.find(name);
            if (it != _parseVarTypes.end()) dst = it->second;
        }
        value = voxWrapOpt(value, dst);

        auto node = std::make_shared<AssignmentNode>(name, value, line);
        auto c = findConstraint(name);
        if (c) node->constraint = c;
        return node;
    }

    AstNodePtr parseVariableDeclaration(const std::string& typeName, const std::string& firstName, bool isConst){
        bool isPriv = takePrivateFlag();
        std::vector<std::string> names { firstName };
        std::vector<AstNodePtr> values;
        std::vector<std::shared_ptr<VarAccessSpec>> accessors;
        std::shared_ptr<VarAccessSpec> firstAccessor;
        if (match(TokenType::Colon)) firstAccessor = parseAccessorSpec(typeName, firstName);
        accessors.push_back(firstAccessor);

        // ??
        checkAccessorConstraintConflict(firstName, firstAccessor);
        if (match(TokenType::ArrowRight)){
            ConstraintSet c = parseConstraint();
            registerConstraint(firstName, c);
        }

        AstNodePtr firstInit;
        if (match(TokenType::Equal)){
            firstInit = parseInitializerExpr(typeName);
            values.push_back(voxWrapOpt(firstInit, typeName));
        } else {
            values.push_back(defaultValue(typeName));
        }

        std::string shortType = lastTypeSegment(typeName);
        bool isClassType = _knownClasses.count(shortType) > 0;
        if (isClassType && firstInit && check(TokenType::Comma) && peek(1).type != TokenType::Identifier){
            // `Class cls = 10, 5;`?
            std::vector<AstNodePtr> args { firstInit };
            while (match(TokenType::Comma)){
                args.push_back(parseExpression());
            }
            values[0] = std::make_shared<NewNode>(typeName, std::move(args),
                                                   current().line, current().col);
        }
        while (match(TokenType::Comma)){
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected variable name after ',' ^^", current().line);
            }
            Token n = advance();
            names.push_back(n.value);
            std::shared_ptr<VarAccessSpec> accessor;
            if (match(TokenType::Colon)) accessor = parseAccessorSpec(typeName, n.value);
            accessors.push_back(accessor);

            // ??
            checkAccessorConstraintConflict(n.value, accessor);
            if (match(TokenType::ArrowRight)){
                ConstraintSet c = parseConstraint();
                registerConstraint(n.value, c);
            }

            if (match(TokenType::Equal)){
                values.push_back(voxWrapOpt(parseInitializerExpr(typeName), typeName));
            } else {
                values.push_back(defaultValue(typeName));
            }
        }
        if (!check(TokenType::Semicolon)){
            raise(EX_SYNTAX,
                  "Expected ';' after variable declaration, but encountered "
                  + tokenTypeName(current().type)
                  + "\n  (hint: did you forget a ';' at the end of the previous line?)",
                  current().line);
        }
        advance();
        auto var = std::make_shared<VariableDeclNode>(typeName, names, values, isConst, _lastToken.line);
        var->accessors = accessors;
        var->sourceFile = _fileName;
        var->sourceLine = getLine(_lastToken.line);
        var->isPrivate = isPriv;
        for (const auto& n : names) {
            _parseVarTypes[n] = typeName;
            _varDeclLine[n] = var->line;
        }
        if (isPriv){
            for (const auto& n : names) _privateGlobals.insert(n);
        }
        return var;
    }

    // ==================== ref lambda ?====================

    // ???lambda ?
    void collectLocalVarNames(const AstNodePtr& node, std::set<std::string>& out){
        if (!node) return;

        // ?LambdaNode?
        if (std::dynamic_pointer_cast<LambdaNode>(node)) return;

        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& n : var->names) out.insert(n);
        }

        for (const auto& c : getChildren(node)){
            collectLocalVarNames(c, out);
        }
    }

    // ?ref lambda ?lambda ?
    void collectUsedNames(const AstNodePtr& node, std::set<std::string>& out){
        if (!node) return;

        if (std::dynamic_pointer_cast<LambdaNode>(node)) return;   // ?

        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            out.insert(v->name);
            return;
        }

        for (const auto& c : getChildren(node)){
            collectUsedNames(c, out);
        }
    }

    // S?ref lambda 117?
    void collectRefLambdas(const AstNodePtr& node,
                           std::vector<LambdaNode*>& out){
        if (!node) return;

        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            if (lam->byRef){
                out.push_back(lam.get());
            }
            // ?lambda 1E?ref lambda?
        }

        for (const auto& c : getChildren(node)){
            collectRefLambdas(c, out);
        }
    }

    // dy ?names ?isHeapCaptured
    void markHeapCaptured(const AstNodePtr& node,
                          const std::set<std::string>& names){
        if (!node) return;
        // ??LambdaNode?lambda ?(*x)

        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& n : var->names){
                if (names.count(n)){
                    var->isHeapCaptured = true;
                }
            }
        }
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            if (names.count(v->name)){
                v->isHeapCaptured = true;
            }
        }

        // ??AssignmentNode
        if (auto a = std::dynamic_pointer_cast<AssignmentNode>(node)){
            if (!a->name.empty() && names.count(a->name)){
                a->isHeapCaptured = true;
            }
        }

        for (const auto& c : getChildren(node)){
            markHeapCaptured(c, names);
        }
    }

    // ?/?ref lambda
    void processRefCapturesInBody(const std::shared_ptr<BlockNode>& body){
        if (!body) return;

        std::vector<LambdaNode*> refLambdas;
        collectRefLambdas(body, refLambdas);
        if (refLambdas.empty()) return;

        std::set<std::string> localVars;
        collectLocalVarNames(body, localVars);

        std::set<std::string> heapVarNames;
        for (auto* lam : refLambdas){
            std::set<std::string> used;
            collectUsedNames(lam->body, used);

            for (const auto& name : used){
                bool isParam = false;
                for (const auto& p : lam->params){
                    if (p.name == name) { isParam = true; break; }
                }
                if (isParam) continue;

                if (localVars.count(name)) {
                    heapVarNames.insert(name);
                    lam->hasHeapCapture = true;   // ??lambda
                }
            }
        }

        if (!heapVarNames.empty()) {
            markHeapCaptured(body, heapVarNames); // ??VariableDecl ?Variable
        }
    }

    AstNodePtr parseFunctionDeclaration(const std::string& returnType, const std::string& name){
        int startLine = _lastToken.line;
        bool isPriv = takePrivateFlag();
        if (isPriv) _privateFunctions.insert(name);
        auto params = parseParamList();

        // ?
        // ?parse() ?
        // ?AST 11?collectNewSignatures() ?
        auto& signatures = _functionSignatures[name];
        bool alreadyRegistered = false;

        for (const auto& existing : signatures){
            if (sameSignature(existing, params)){
                alreadyRegistered = true;
                break;
            }
        }

        if (!alreadyRegistered){
            signatures.push_back(params);
        }

        _voxFunctionNames.insert(name);
        // ?? sigName` ?`: a.b.sigName`
        std::vector<std::string> subscribesTo;
        std::vector<int> subscribeOrders;
        if (check(TokenType::Colon)){
            advance();   // :

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX,
                      "Expected signal name after ':'", current().line);
            }

            std::string first = advance().value;
            std::string sigName = first;
            std::string rawPath = first;

            // ?namespace 7417?
            auto it = _namespaceAliases.find(first);
            if (it != _namespaceAliases.end()) sigName = it->second;

            while (check(TokenType::Dot) &&
                   peek(1).type == TokenType::Identifier){
                advance();
                Token seg = advance();
                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()){
                    sigName = aliasIt->second;
                    rawPath = candidate;
                    continue;
                }
                sigName += "::" + seg.value;
                rawPath = candidate;
            }

            // : signal(order=2)
            int order = 0;
            if (match(TokenType::LParen)) {
                if (!check(TokenType::Identifier) || current().value != "order") {
                    throwAtLine(EX_SYNTAX,
                        "signal subscription only accepts named 'order=...'",
                        current().line);
                }
                advance();
                eat(TokenType::Equal);
                if (!check(TokenType::Number)) {
                    throwAtLine(EX_SYNTAX,
                        "signal 'order' must be an integer literal",
                        current().line);
                }
                order = (int)std::stoll(current().value);
                advance();
                if (match(TokenType::Comma)) {
                    throwAtLine(EX_SYNTAX,
                        "signal subscription only accepts 'order=...', no positional arguments",
                        current().line);
                }
                eat(TokenType::RParen);
            }
            subscribesTo.push_back(sigName);
            subscribeOrders.push_back(order);
        }
        //
        if (match(TokenType::Semicolon)){
            auto fn = std::make_shared<FunctionDeclNode>(
                returnType, name, params, nullptr, false, startLine);
            fn->isPrivate = isPriv;
            fn->subscribesTo = subscribesTo;
            fn->subscribesToOrders = subscribeOrders;
            return fn;
        }

        // ??const?typeCheckStmt ?
        bool isInvalidConst = false;
        if (check(TokenType::KwConst)){
            advance();
            isInvalidConst = true;
        }

        // ??async ?Task<...>?
        bool savedAsync = _inAsyncContext;
        _inAsyncContext = (returnType.find("Task<") != std::string::npos);

        // ??return ?
        std::string savedRet = _currentFnReturnType;
        _currentFnReturnType = returnType;

        // ??
        _functionScopeBase.push_back(_scopeVarStack.size());
        _scopeVarStack.push_back({});
        for (const auto& p : params){
            _scopeVarStack.back().push_back(p.name);
            _parseVarTypes[p.name] = p.type;
        }

        auto body = std::make_shared<BlockNode>();
        // ??`{ ... }` ?
        parseBlockOrStatementInto(body);

        _inAsyncContext = savedAsync;      // ??
        _currentFnReturnType = savedRet;   // ??

        _scopeVarStack.pop_back();   // ??
        if (!_functionScopeBase.empty()) _functionScopeBase.pop_back();

        auto fn = std::make_shared<FunctionDeclNode>(
            returnType, name, params, body, false, startLine);
        fn->isPrivate = isPriv;
        fn->isConst = isInvalidConst; // ??
        fn->subscribesTo = subscribesTo;
        fn->subscribesToOrders = subscribeOrders;
        return fn;
    }


    // ---------------- ?----------------
    bool looksLikeAssignmentPrefix() const {
        if (!check(TokenType::Identifier)) return false;
        std::size_t i = 1;
        while (_pos + i < _tokens.size()){
            TokenType t = _tokens[_pos + i].type;
            if (t == TokenType::LBracket){
                int depth = 1;
                i++;
                while (_pos + i < _tokens.size() && depth > 0){
                    TokenType tt = _tokens[_pos + i].type;
                    if (tt == TokenType::LBracket) depth++;
                    else if (tt == TokenType::RBracket) depth--;
                    i++;
                }
            } else if (t == TokenType::Dot){
                i++;
                if (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Identifier){
                    i++;
                } else {
                    break;
                }
            } else {
                break;
            }
        }
        if (_pos + i >= _tokens.size()) return false;
        TokenType t = _tokens[_pos + i].type;

        // ?
        if (t == TokenType::Equal
            || t == TokenType::PlusEqual
            || t == TokenType::SubEqual
            || t == TokenType::MulEqual
            || t == TokenType::DivEqual
            || t == TokenType::ModEqual){
            return true;
        }

        // ?i++ ; / i-- ;   ??i++ ?';' ?
        if (t == TokenType::PlusPlus || t == TokenType::SubSub){
            return (i + 1 < _tokens.size()
                    && _tokens[_pos + i + 1].type == TokenType::Semicolon);
        }
        return false;
    }

    // ?assign-expr:  a = 1 ; b = 2 ; c
    // allowComma = true ?`(a = 1, b)` ?
    // ?`width=320, height=240` ?
    // ?nullptrs ?
    // ?_pos ?finalExpr ?` ?`)`?
    AstNodePtr tryParseAssignExpr(bool allowComma = false){
        if (!looksLikeAssignmentPrefix()) return nullptr;

        std::size_t save = _pos;
        std::vector<AssignPair> assigns;

        while (true){
            if (!looksLikeAssignmentPrefix()) break;

            int assignLine = current().line;

            AstNodePtr lhs = parsePostfix(parsePrimary());

            std::string opStr;
            AstNodePtr rhs;

            // ?parsePostfix ?i++ / i--
            if (auto pi = std::dynamic_pointer_cast<PostIncrementNode>(lhs)){
                opStr = pi->isDecrement ? "-=" : "+=";
                rhs = std::make_shared<NumberNode>(1, "1");
                lhs = pi->target;   // ?target ?
            }
            else if (check(TokenType::Equal)){          opStr = "=";  advance();
                rhs = parseExpression(); }
            else if (check(TokenType::PlusEqual)){      opStr = "+="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::SubEqual)){       opStr = "-="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::MulEqual)){       opStr = "*="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::DivEqual)){       opStr = "/="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::ModEqual)){       opStr = "%="; advance();
                rhs = parseExpression(); }
            else {
                if (assigns.empty()){ _pos = save; return nullptr; }
                raise(EX_SYNTAX,
                      "Expected '=', '+=', '-=', '*=', '/=', or '%=' "
                      "after assignment target",
                      current().line);
            }

            AssignPair p;
            p.target = lhs;
            p.op = opStr;
            p.value = rhs;
            p.line = assignLine;
            assigns.push_back(p);

            if (!(match(TokenType::Semicolon) || (allowComma && match(TokenType::Comma)))){
                if (assigns.size() == 1){
                    _pos = save;
                    return nullptr;
                }
                raise(EX_SYNTAX,
                      "Expected ';' or ',' after assignment in assign-expression",
                      current().line);
            }
        }

        AstNodePtr finalExpr = parseExpression();
        return std::make_shared<AssignExprNode>(assigns, finalExpr);
    }

    // ??RHS ?
    //   ?`(...) =>` ?lambda ?LHS ?
    //   
    AstNodePtr parseInitializerExpr(const std::string& typeName){
        if (check(TokenType::LParen)){
            std::size_t i = 1;
            int depth = 1;
            std::size_t closeIdx = 0;
            while (_pos + i < _tokens.size() && depth > 0){
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::LParen) depth++;
                else if (t == TokenType::RParen){
                    depth--;
                    if (depth == 0){ closeIdx = _pos + i; break; }
                }
                i++;
            }
            if (closeIdx > 0 && closeIdx + 1 < _tokens.size()
                && _tokens[closeIdx + 1].type == TokenType::Arrow){
                return parseArgument(typeName);
            }
            if (closeIdx > 0) {
                int d = 0; bool hasSemi = false;
                for (std::size_t j = _pos + 1; j < closeIdx; ++j) {
                    auto tt = _tokens[j].type;
                    if (tt == TokenType::LParen || tt == TokenType::LBracket || tt == TokenType::LBrace) ++d;
                    else if (tt == TokenType::RParen || tt == TokenType::RBracket || tt == TokenType::RBrace) --d;
                    else if (tt == TokenType::Semicolon && d == 0) { hasSemi = true; break; }
                }
                if (hasSemi) return parseBlockExpression();
            }
        }
        return parseExpression();
    }

    AstNodePtr parseBlockExpression() {
        eat(TokenType::LParen);
        auto body = std::make_shared<BlockNode>();
        AstNodePtr last;
        // ????
        struct NoInitVar { std::string name; int line; std::size_t declIdx; };
        std::vector<NoInitVar> noInitVars;
        while (!check(TokenType::RParen) && !check(TokenType::END)) {
            std::string curType = tokenTypeName(current().type);
            bool typeStart = (curType == "int" || curType == "string" || curType == "double" ||
                              curType == "float" || curType == "bool" || curType == "any" ||
                              curType == "int64" || curType == "int32" || curType == "int8" ||
                              curType == "int16");
            if (typeStart) {
                std::string vt = parseTypeName();
                Token nm = advance();
                std::vector<AstNodePtr> inits;
                bool hasInit = false;
                if (match(TokenType::Equal)) {
                    inits.push_back(parseExpression());
                    hasInit = true;
                }
                eat(TokenType::Semicolon);
                body->add(std::make_shared<VariableDeclNode>(vt, std::vector<std::string>{nm.value},
                                                             inits, false, nm.line));
                if (!_scopeVarStack.empty()) {
                    _scopeVarStack.back().push_back(nm.value);
                    _parseVarTypes[nm.value] = vt;
                }
                if (!hasInit) {
                    noInitVars.push_back({nm.value, nm.line, body->statements.size() - 1});
                }
            } else {
                int ln = current().line;

                // ??++ / --?
                //   ?+= / -=?
                if (check(TokenType::PlusPlus) || check(TokenType::SubSub)) {
                    bool dec = check(TokenType::SubSub);
                    raise(EX_SYNTAX,
                          std::string("'") + (dec ? "--" : "++") +
                          "' is not supported in a block expression; use '" +
                          (dec ? "x -= 1" : "x += 1") + "' instead",
                          current().line);
                }

                AstNodePtr e = parseExpression();

                // ??= += -= *= /= %=
                std::string op;
                if (match(TokenType::Equal))          op = "=";
                else if (match(TokenType::PlusEqual)) op = "+=";
                else if (match(TokenType::SubEqual))  op = "-=";
                else if (match(TokenType::MulEqual))  op = "*=";
                else if (match(TokenType::DivEqual))  op = "/=";
                else if (match(TokenType::ModEqual))  op = "%=";

                if (!op.empty()) {
                    AstNodePtr v = parseExpression();
                    if (auto vv = std::dynamic_pointer_cast<VariableNode>(e)) {
                        auto as = makeAssign(vv->name, v, ln);
                        if (op != "=") { as->isCompound = true; as->compoundOp = op; }
                        e = as;
                    } else {
                        auto as = std::make_shared<AssignmentNode>(e, v, ln);
                        if (op != "=") { as->isCompound = true; as->compoundOp = op; }
                        e = as;
                    }
                }
                if (match(TokenType::Semicolon)) body->add(std::make_shared<ExpressionStatementNode>(e));
                else { last = e; break; }
            }
        }
        eat(TokenType::RParen);
        if (!last) last = std::make_shared<NullNode>();

        // ??++ / -- ?
        auto reportPostInc = [&](const AstNodePtr& node) {
            if (auto pi = findPostIncrement(node)) {
                raise(EX_SYNTAX,
                      std::string("'") + (pi->isDecrement ? "--" : "++") +
                      "' is not supported in a block expression; use '" +
                      (pi->isDecrement ? "x -= 1" : "x += 1") + "' instead",
                      pi->line);
            }
        };
        reportPostInc(body);
        reportPostInc(last);

        // ??`int x;`?/ ref ?
        //   ???warning?
        if (!noInitVars.empty()){
            auto assignsVar = [&](const AstNodePtr& node, const std::string& varName) -> bool {
                if (!node) return false;
                std::function<bool(const AstNodePtr&)> walk = [&](const AstNodePtr& n) -> bool {
                    if (!n) return false;
                    // lambda / ?
                    if (std::dynamic_pointer_cast<LambdaNode>(n) ||
                        std::dynamic_pointer_cast<NestedFunctionNode>(n)) return false;
                    if (auto as = std::dynamic_pointer_cast<AssignmentNode>(n)){
                        if (as->name == varName) return true;
                    }
                    if (auto ra = std::dynamic_pointer_cast<RefArgNode>(n)){
                        if (auto v = std::dynamic_pointer_cast<VariableNode>(ra->target)){
                            if (v->name == varName) return true;   // ref ?
                        }
                    }
                    for (const auto& c : getChildren(n)){
                        if (walk(c)) return true;
                    }
                    return false;
                };
                return walk(node);
            };

            for (const auto& entry : noInitVars){
                bool assigned = false;
                for (std::size_t k = entry.declIdx + 1; k < body->statements.size() && !assigned; ++k){
                    assigned = assignsVar(body->statements[k], entry.name);
                }
                if (!assigned) assigned = assignsVar(last, entry.name);
                if (!assigned){
                    warn(entry.line,
                         "variable '" + entry.name + "' is declared without a value and never "
                         "assigned in this block expression");
                }
            }
        }

        return std::make_shared<BlockExprNode>(body, last);
    }

    // ??++ / --?
    //   lambda / ?
    std::shared_ptr<PostIncrementNode> findPostIncrement(const AstNodePtr& node) {
        if (!node) return nullptr;
        if (auto pi = std::dynamic_pointer_cast<PostIncrementNode>(node)) return pi;
        if (std::dynamic_pointer_cast<LambdaNode>(node) ||
            std::dynamic_pointer_cast<NestedFunctionNode>(node)) return nullptr;
        for (const auto& c : getChildren(node)) {
            if (auto r = findPostIncrement(c)) return r;
        }
        return nullptr;
    }

    AstNodePtr parseArgument(const std::string& expectedType = ""){
        // ??lambda?...) => ...`
        if (check(TokenType::LParen)){
            std::size_t i = 1;
            int depth = 1;
            std::size_t closeIdx = 0;
            while (_pos + i < _tokens.size() && depth > 0){
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::LParen) depth++;
                else if (t == TokenType::RParen){
                    depth--;
                    if (depth == 0){ closeIdx = _pos + i; break; }
                }
                i++;
            }
            bool isImplicitLambda =
                (closeIdx > 0 && closeIdx + 1 < _tokens.size()
                 && _tokens[closeIdx + 1].type == TokenType::Arrow);

            if (isImplicitLambda){
                std::string resolvedExpected = expectedType;
                if (resolvedExpected.empty()){
                    // ??any
                    resolvedExpected = "any";
                }
                // ?expectedType ?resolvedExpected?6235 ?
                // ?(expectedType == "any") ?if (resolvedExpected == "any")
                // splitFunctionType(expectedType, ...) ?splitFunctionType(resolvedExpected, ...)

                // ??any ?
                int startLine = current().line;
                advance();   // (
                std::vector<std::string> paramNames;
                if (!check(TokenType::RParen)){
                    do {
                        if (!check(TokenType::Identifier)){
                            raise(EX_SYNTAX,
                                  "Expected parameter name in implicit lambda",
                                  current().line);
                        }
                        paramNames.push_back(advance().value);
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RParen);
                eat(TokenType::Arrow);   // =>

                std::string retType;
                std::vector<std::string> paramTypes;

                if (resolvedExpected == "any"){
                    // ??any??any
                    retType = "any";
                    paramTypes.assign(paramNames.size(), "any");
                } else {
                    if (!splitFunctionType(resolvedExpected, retType, paramTypes)){
                        raise(EX_TYPE,
                              "context parameter type '" + resolvedExpected
                              + "' is not a function type; cannot infer lambda types",
                              startLine);
                    }
                    if (paramNames.size() != paramTypes.size()){
                        raise(EX_TYPE,
                              "lambda has " + std::to_string(paramNames.size())
                              + " parameter(s), but context type '" + resolvedExpected
                              + "' expects " + std::to_string(paramTypes.size()),
                              startLine);
                    }
                }

                std::vector<LambdaParam> params;
                for (std::size_t k = 0; k < paramNames.size(); ++k){
                    LambdaParam p;
                    p.type = paramTypes[k];
                    p.name = paramNames[k];
                    params.push_back(p);
                }

                bool byRef = false;
                if (match(TokenType::KwRef)){
                    byRef = true;
                }

                _scopeVarStack.push_back({});
                for (const auto& p : params){
                    _scopeVarStack.back().push_back(p.name);
                    _parseVarTypes[p.name] = p.type;   // ?
                }

                // ??lambda 13?retType ?
                std::string savedRet = _currentFnReturnType;
                _currentFnReturnType = retType;

                std::shared_ptr<BlockNode> body;
                if (check(TokenType::LBrace)){
                    advance();
                    body = std::make_shared<BlockNode>();
                    parseBlockInto(body);
                    eat(TokenType::RBrace);
                } else {
                    if (retType == "void"){
                        _scopeVarStack.pop_back();
                        raise(EX_TYPE,
                              "single-expression lambda requires a non-void return type; "
                              "use `(...) => { ... }` for void lambdas",
                              startLine);
                    }
                    AstNodePtr expr = parseExpression();
                    body = std::make_shared<BlockNode>();
                    // ??parseStatementInto?
                    body->add(std::make_shared<ReturnNode>(
                        voxWrapOpt(expr, retType), startLine));
                }

                _currentFnReturnType = savedRet;   // ??
                _scopeVarStack.pop_back();

                return std::make_shared<LambdaNode>(
                    retType, params, body, byRef, startLine);
            }
        }

        if (check(TokenType::KwRef)){
            advance();
            AstNodePtr e = parseExpression();

            // ?ref M?
            bool isLValue =
                std::dynamic_pointer_cast<VariableNode>(e)    ||
                std::dynamic_pointer_cast<MemberAccessNode>(e)||
                std::dynamic_pointer_cast<IndexNode>(e)       ||
                std::dynamic_pointer_cast<SelfNode>(e);
            if (!isLValue){
                raise(EX_TYPE,
                    "ref argument must be an lvalue (variable, member, index, or self)",
                    current().line);
            }

            auto refNode = std::make_shared<RefArgNode>(e);
            refNode->isCallArgument = true;

            // ???C++ ?std::optional<T>?
            //   ?T& ?Debug.vin(text, ref x)?
            std::string tname;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(e)){
                tname = lookupVarType(v->name);
                if (tname.empty() || tname == "?"){
                    auto it = _parseVarTypes.find(v->name);
                    if (it != _parseVarTypes.end()) tname = it->second;
                }
            } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(e)){
                // f.value / obj.value
                auto cit = _classFieldTypes.find(_currentClassName);
                if (cit != _classFieldTypes.end()){
                    auto fit = cit->second.find(m->member);
                    if (fit != cit->second.end()) tname = fit->second;
                }
                if (tname.empty()) tname = m->objectType;   // ?
            } else if (auto idx = std::dynamic_pointer_cast<IndexNode>(e)){
                tname = "?";   // ?
            }

            if (!tname.empty() && tname != "?" && tname.back() == '?'){
                refNode->targetIsOptional = true;
            }
            return refNode;
        }

        if (auto ae = tryParseAssignExpr()){
            return ae;
        }

        if (looksLikeAssignmentPrefix()){
            std::size_t save = _pos;
            AstNodePtr lhs = parsePostfix(parsePrimary());
            if (check(TokenType::Equal)){
                advance();
                AstNodePtr rhs = parseExpression();
                if (auto v = std::dynamic_pointer_cast<VariableNode>(lhs)){
                    return std::make_shared<NamedArgNode>(v->name, rhs);
                }
            }
            _pos = save;
        }
        return parseExpression();
    }

    void collectUsedVariableNames(const AstNodePtr& node) {
        if (!node) return;

        // VariableNode ?
        // VariableDeclNode 1?VariableNode?
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)) {
            _varUsed.insert(v->name);
            return;
        }

        for (const auto& child : getChildren(node)) {
            collectUsedVariableNames(child);
        }
    }

    // ??(? ?
    //   "int(int, string)" ?ret="int", params=["int", "string"]
    //   "void()"           ?ret="void", params=[]
    static bool splitFunctionType(const std::string& typeName,
                                  std::string& ret,
                                  std::vector<std::string>& params)
    {
        if (typeName.empty() || typeName.back() != ')') return false;
        auto open = typeName.find('(');
        if (open == std::string::npos) return false;

        ret = typeName.substr(0, open);
        while (!ret.empty() && ret.back() == ' ') ret.pop_back();
        while (!ret.empty() && ret.front() == ' ') ret.erase(ret.begin());

        std::string paramsStr = typeName.substr(open + 1, typeName.size() - open - 2);
        params.clear();

        auto trim = [](std::string s){
            while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
                s.erase(s.begin());
            while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
                s.pop_back();
            return s;
        };

        if (paramsStr.empty()) return true;

        int depth = 0;
        std::size_t start = 0;
        for (std::size_t i = 0; i < paramsStr.size(); ++i){
            char c = paramsStr[i];
            if (c == '<' || c == '(') depth++;
            else if (c == '>' || c == ')') depth--;
            else if (c == ',' && depth == 0){
                params.push_back(trim(paramsStr.substr(start, i - start)));
                start = i + 1;
            }
        }
        std::string last = trim(paramsStr.substr(start));
        if (!last.empty()) params.push_back(last);

        return true;
    }

    // ?@name ?@name(arg1, arg2, ...)
    // ?current() ?At
    std::vector<Attribute> parseAttributes(){
        std::vector<Attribute> attrs;
        while (check(TokenType::At)){
            int attrLine = current().line;
            advance();                               // ?'@'

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected attribute name after '@'", attrLine);
            }
            
            Token nameTok = advance();
            std::string attrName = nameTok.value;
            std::string rawPath = attrName;

            // ??module ?vox_mod_Code_module?
            auto it = _namespaceAliases.find(attrName);
            if (it != _namespaceAliases.end()) {
                attrName = it->second;
            }

            // ?S?a.b.c ?
            while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier) {
                advance(); // ?.
                Token seg = advance();
                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()) {
                    attrName = aliasIt->second;
                    rawPath = candidate;
                } else {
                    attrName += "::" + seg.value;
                    rawPath = candidate;
                }
            }

            Attribute attr;
            attr.name = attrName;
            attr.line = attrLine;

            // ?
            if (match(TokenType::LParen)){
                if (!check(TokenType::RParen)){
                    do {
                        attr.args.push_back(parseExpression()); // ?
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RParen);
            }

            attrs.push_back(std::move(attr));
        }
        return attrs;
    }

    // ??program 1u111?
    void collectNewSignatures(const std::shared_ptr<ProgramNode>& program){
        while (_collectedStmtCount < program->statements.size()){
            collectSignatures(program->statements[_collectedStmtCount]);
            _collectedStmtCount++;
        }
    }

    // ---------- S?----------
    void collectSignatures(AstNodePtr node, const std::string& nsPrefix = ""){
        if (!node) return;

        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (fn->isModify) {
                _modifyFunctions.insert(fn->name);
            }
            if (fn->templateParams.empty()){
                _functionSignatures[fn->name].push_back(fn->params);
                _functionReturnTypes[fn->name] = fn->returnType;
            } else {
                _functionSignatures[fn->name];
                _genericFunctions.insert(fn->name);
            }
            
            // ?17?body ?defined?body ?extern ??declaredOnly
            if (fn->body){
                _definedFunctionNames.insert(fn->name);
            } else if (!fn->isExtern && fn->templateParams.empty()){
                if (!_declaredOnlyFunctionNames.count(fn->name)){
                    _declaredOnlyFunctionNames[fn->name] = fn->line;
                }
            }
            
            if (fn->body) collectSignatures(fn->body, nsPrefix);
        } else if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            // ??
            std::string fullClsName = nsPrefix.empty() ? cls->name : (nsPrefix + "::" + cls->name);

            // ?ruct ?_init_ ??
            bool hasUserInit = false;
            for (const auto& m : cls->methods){
                if (m.isCtor){ hasUserInit = true; break; }
            }
            if (cls->isStruct && !hasUserInit){
                std::vector<Param> autoCtorParams;
                for (const auto& f : cls->fields){
                    if (f.isStatic) continue;
                    Param p;
                    p.type = f.typeName;
                    p.name = f.name;
                    p.defaultValue = f.init;   // ?struct ???
                    autoCtorParams.push_back(p);
                }
                _functionSignatures[fullClsName].push_back(autoCtorParams);
                if (fullClsName != cls->name){
                    _functionSignatures[cls->name].push_back(autoCtorParams);
                }
            }

            if (cls->templateParams.empty()){
                for (const auto& m : cls->methods){
                    _functionSignatures[fullClsName + "." + m.name].push_back(m.params);
                    if (!m.isCtor && !m.isDtor && !m.returnType.empty()){
                        _functionReturnTypes[fullClsName + "." + m.name] = m.returnType;
                    }
                    if (m.isCtor){
                        _functionSignatures[fullClsName].push_back(m.params);
                        _functionSignatures[fullClsName + "._init_"].push_back(m.params);
                    }
                }
            } else {
                // ??"any"
                _functionSignatures[fullClsName];
                for (const auto& m : cls->methods){
                    _functionSignatures[fullClsName + "." + m.name];
                    if (!m.isCtor && !m.isDtor && !m.returnType.empty()){
                        _functionReturnTypes[fullClsName + "." + m.name] = "any";
                    }
                }
            }
            for (const auto& m : cls->methods){
                if (m.name == "_bool_" && !m.isStatic && !m.isCtor && m.params.empty()){
                    _classesWithBoolOp.insert(cls->name);
                }
            }
            for (const auto& m : cls->methods){
                if (m.body) collectSignatures(m.body);
            }
            bool hasStart = false;
            bool hasEnd = false;
            for (const auto& m : cls->methods){
                if (m.name == "_startWith_" && !m.isStatic && !m.isCtor) hasStart = true;
                if (m.name == "_endWith_" && !m.isStatic && !m.isCtor) hasEnd = true;
            }
            if (hasStart && hasEnd) {
                _classesWithWith.insert(cls->name);
            }
        } else if (auto eb = std::dynamic_pointer_cast<ExternBlockNode>(node)){
            for (const auto& d : eb->decls){
                if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(d)){
                    _externFunctions.insert(fn->name); // ??
                    if (fn->templateParams.empty()){
                        _functionSignatures[fn->name].push_back(fn->params);
                    } else {
                        _functionSignatures[fn->name];   // ??
                    }
                }
            }
        } else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            std::string newPrefix = nsPrefix.empty() ? ns->name : (nsPrefix + "::" + ns->name);
            for (const auto& s : ns->statements){
                if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(s)) {
                    std::string fullName = newPrefix + "::" + fn->name;
                    if (fn->templateParams.empty()) {
                        _functionSignatures[fullName].push_back(fn->params);
                        _functionReturnTypes[fullName] = fn->returnType;
                    } else {
                        _functionSignatures[fullName];
                        _genericFunctions.insert(fullName);
                    }
                    
                    if (fn->body){
                        _definedFunctionNames.insert(fn->name);
                    } else if (!fn->isExtern && fn->templateParams.empty()){
                        if (!_declaredOnlyFunctionNames.count(fn->name)){
                            _declaredOnlyFunctionNames[fn->name] = fn->line;
                        }
                    }
                    
                    if (fn->body) collectSignatures(fn->body, newPrefix);
                } else {
                    collectSignatures(s, newPrefix);   // ??
                }
            }
        } else if (auto blk = std::dynamic_pointer_cast<BlockNode>(node)){
            for (const auto& s : blk->statements) collectSignatures(s, nsPrefix);
        } else if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            if (lam->body) collectSignatures(lam->body, nsPrefix);
        }
    }

    // ?extern ?
    void collectVoxFunctionNames(AstNodePtr node){
        if (!node) return;

        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (!fn->isExtern){
                _voxFunctionNames.insert(fn->name);
            }
            return;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& s : ns->statements){
                collectVoxFunctionNames(s);
            }
            return;
        }
    }

    // ?Vox ?+ ?vox_ ?
    void renameVoxFunctions(AstNodePtr node){
        if (!node) return;

        // 1?
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (!fn->isExtern && _voxFunctionNames.count(fn->name)){
                fn->name = "vox_" + fn->name;
            }
            // ?body?
        }

        // ?
        if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
            if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                if (_voxFunctionNames.count(v->name)){
                    v->name = "vox_" + v->name;
                }
            }
        }

        // ?
        for (const auto& c : getChildren(node)){
            renameVoxFunctions(c);
        }
    }

    // ---------- ?----------
    std::vector<AstNodePtr> getChildren(const AstNodePtr& node){
        std::vector<AstNodePtr> result;
        if (!node) return result;

        if (auto n = std::dynamic_pointer_cast<OptUnwrapNode>(node)) {
            result.push_back(n->inner);
            return result;
        }

        if (auto n = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            if (n->object) result.push_back(n->object);
        } else if (auto n = std::dynamic_pointer_cast<IndexNode>(node)){
            if (n->object) result.push_back(n->object);
            if (n->index)  result.push_back(n->index);
        } else if (auto n = std::dynamic_pointer_cast<AssignExprNode>(node)){
            for (auto& p : n->assigns){
                if (p.target) result.push_back(p.target);
                if (p.value)  result.push_back(p.value);
            }
            if (n->finalExpr) result.push_back(n->finalExpr);
        } else if (auto n = std::dynamic_pointer_cast<DeclExprNode>(node)){
            for (const auto& d : n->decls) if (d) result.push_back(d);
            if (n->result) result.push_back(n->result);
        } else if (auto n = std::dynamic_pointer_cast<UnaryNode>(node)){
            if (n->operand) result.push_back(n->operand);
        } else if (auto n = std::dynamic_pointer_cast<PostIncrementNode>(node)){
            if (n->target) result.push_back(n->target);
        } else if (auto n = std::dynamic_pointer_cast<CallNode>(node)){
            if (n->callee) result.push_back(n->callee);
            for (const auto& a : n->args) if (a) result.push_back(a);
        } else if (auto n = std::dynamic_pointer_cast<IsNullNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<NewNode>(node)){
            for (const auto& a : n->args) if (a) result.push_back(a);
        } else if (auto n = std::dynamic_pointer_cast<CastNode>(node)){
            if (n->expr) result.push_back(n->expr);
            if (n->extraArg) result.push_back(n->extraArg);
        } else if (auto n = std::dynamic_pointer_cast<IsNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<TypeofNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<HasAttrNode>(node)){
            if (n->object) result.push_back(n->object);
            if (n->attrExpr) result.push_back(n->attrExpr);
        } else if (auto n = std::dynamic_pointer_cast<TernaryNode>(node)){
            if (n->condition) result.push_back(n->condition);
            if (n->thenExpr) result.push_back(n->thenExpr);
            if (n->elseExpr) result.push_back(n->elseExpr);
        } else if (auto n = std::dynamic_pointer_cast<LambdaNode>(node)){ //?
            if (n->body) result.push_back(n->body);                       //?
        } else if (auto n = std::dynamic_pointer_cast<NestedFunctionNode>(node)){
            if (n->body) result.push_back(n->body);                       //?
        } else if (auto n = std::dynamic_pointer_cast<ExpressionStatementNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<NullCoalesceNode>(node)){
            if (n->left)  result.push_back(n->left);
            if (n->right) result.push_back(n->right);
        } else if (auto n = std::dynamic_pointer_cast<BinaryNode>(node)){
            if (n->left)  result.push_back(n->left);
            if (n->right) result.push_back(n->right);
        } else if (auto n = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& v : n->values) if (v) result.push_back(v);
        } else if (auto n = std::dynamic_pointer_cast<AssignmentNode>(node)){
            if (n->target) result.push_back(n->target);
            if (n->value)  result.push_back(n->value);
        } else if (auto n = std::dynamic_pointer_cast<ListLiteralNode>(node)){
            for (const auto& x : n->items) if (x) result.push_back(x);
        } else if (auto n = std::dynamic_pointer_cast<ArrayLiteralNode>(node)){
            for (const auto& x : n->items) if (x) result.push_back(x);
        } else if (auto n = std::dynamic_pointer_cast<DictLiteralNode>(node)){
            for (const auto& k : n->keys)   if (k) result.push_back(k);
            for (const auto& v : n->values) if (v) result.push_back(v);
        } else if (auto n = std::dynamic_pointer_cast<DeleteNode>(node)){
            if (n->target) result.push_back(n->target);
        } else if (auto n = std::dynamic_pointer_cast<BlockExprNode>(node)){
            // ?(stmt; expr) ?
            //   ?typeCheck?
            if (n->stmts) result.push_back(n->stmts);
            if (n->last)  result.push_back(n->last);
        } else if (auto n = std::dynamic_pointer_cast<TupleNode>(node)){
            // ??
            //   ver used?
            for (const auto& x : n->items) if (x) result.push_back(x);
        } else if (auto n = std::dynamic_pointer_cast<ListCompNode>(node)){
            // ??/ ?/ when / while ?
            if (n->expr) result.push_back(n->expr);
            for (const auto& v : n->vars) {
                if (v.iterable) result.push_back(v.iterable);
                if (v.assignValue) result.push_back(v.assignValue);
            }
            if (n->condition) result.push_back(n->condition);
            if (n->whileCond) result.push_back(n->whileCond);
        } else if (auto n = std::dynamic_pointer_cast<BlockNode>(node)){
            for (const auto& s : n->statements) if (s) result.push_back(s);
        } else if (auto n = std::dynamic_pointer_cast<TryNode>(node)){
            if (n->tryBody)     result.push_back(n->tryBody);
            for (const auto& c : n->catches){
                if (c.body) result.push_back(c.body);
            }
            if (n->finallyBody) result.push_back(n->finallyBody);
        } else if (auto n = std::dynamic_pointer_cast<AwaitNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<SwitchNode>(node)){
            if (n->expr) result.push_back(n->expr);
            for (const auto& c : n->cases){
                if (c.value) result.push_back(c.value);
                if (c.whenCond) result.push_back(c.whenCond); // ?
                if (c.body)  result.push_back(c.body);
            }
        } else if (auto n = std::dynamic_pointer_cast<WithNode>(node)){   // ?
            if (n->init) result.push_back(n->init);
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<RaiseNode>(node)){
            if (n->message) result.push_back(n->message);
        } else if (std::dynamic_pointer_cast<BreakNode>(node)){
            // ?
        } else if (std::dynamic_pointer_cast<ContinueNode>(node)){
            // ?
        } else if (auto n = std::dynamic_pointer_cast<ReturnNode>(node)){
            if (n->expression) result.push_back(n->expression);
        } else if (auto n = std::dynamic_pointer_cast<ForNode>(node)){
            if (n->init) result.push_back(n->init);
            if (n->cond) result.push_back(n->cond);
            if (n->step) result.push_back(n->step);
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<WhileNode>(node)){
            if (n->condition) result.push_back(n->condition);
            if (n->body)      result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<DoWhileNode>(node)){
            if (n->body)      result.push_back(n->body);
            if (n->condition) result.push_back(n->condition);
        } else if (auto n = std::dynamic_pointer_cast<ForeachNode>(node)){
            for (const auto& v : n->vars) if (v.iterable) result.push_back(v.iterable);
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<IfNode>(node)){
            if (n->condition)  result.push_back(n->condition);
            if (n->thenBody)   result.push_back(n->thenBody);
            if (n->elseBranch) result.push_back(n->elseBranch);
        } else if (auto n = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            for (const auto& p : n->params) if (p.defaultValue) result.push_back(p.defaultValue);
            for (const auto& attr : n->attributes) {
                for (const auto& arg : attr.args) {
                    if (arg) result.push_back(arg);
                }
            }
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<ExternBlockNode>(node)){
            for (const auto& d : n->decls) if (d) result.push_back(d);
        } else if (auto n = std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& s : n->statements) if (s) result.push_back(s);
        } else if (auto n = std::dynamic_pointer_cast<ClassNode>(node)){
            for (const auto& f : n->fields) if (f.init) result.push_back(f.init);
            for (const auto& m : n->methods){
                for (const auto& p : m.params) if (p.defaultValue) result.push_back(p.defaultValue);
                if (m.body) result.push_back(m.body);
            }
        } else if (auto n = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : n->statements) if (s) result.push_back(s);
        } else if (auto n = std::dynamic_pointer_cast<NamedArgNode>(node)){
            if (n->value) result.push_back(n->value);
        } else if (auto n = std::dynamic_pointer_cast<RefArgNode>(node)){
            if (n->target) result.push_back(n->target);
        }
        return result;
    }

    // ---------- ?----------
    void resolveCalls(const AstNodePtr& node){
        if (!node) return;
        if (auto call = std::dynamic_pointer_cast<CallNode>(node)){

            // ?17?
            std::string sigName;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                sigName = v->name;
            } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call->callee)){
                sigName = pathTextOf(call->callee);
            }

            bool isSignal = false;
            if (!sigName.empty()){
                // 1) ?
                isSignal = (_signalSignatures.count(sigName) > 0);
                // 2) ?"::" ?
                if (!isSignal){
                    auto nsPos = sigName.rfind("::");
                    if (nsPos != std::string::npos){
                        isSignal = (_signalSignatures.count(sigName.substr(nsPos + 2)) > 0);
                    }
                }
                // ?2.5) ?'.' ?'::' s.e ?s::e?
                if (!isSignal && sigName.find('.') != std::string::npos){
                    std::string fullNs;
                    for (char c : sigName){
                        if (c == '.') fullNs += "::";
                        else          fullNs += c;
                    }
                    if (_signalSignatures.count(fullNs) > 0){
                        isSignal = true;
                    }
                }
                // 3) ?alias
                if (!isSignal){
                    auto it = _namespaceAliases.find(sigName);
                    if (it != _namespaceAliases.end()){
                        isSignal = (_signalSignatures.count(it->second) > 0);
                    }
                }
                // 4) ?alias ?e ?vox_mod_a::e?
                if (!isSignal){
                    std::size_t dot = std::string::npos;
                    std::string head = sigName;
                    while ((dot = head.rfind('.')) != std::string::npos){
                        std::string prefix = head.substr(0, dot);
                        auto pit = _namespaceAliases.find(prefix);
                        if (pit != _namespaceAliases.end()){
                            std::string expanded = pit->second + "::" + head.substr(dot + 1);
                            isSignal = (_signalSignatures.count(expanded) > 0);
                            break;
                        }
                        head = prefix;
                    }
                }
            }

            if (isSignal){
                call->isSignalCall = true;
            } else if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                std::string nm = v->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() && nm.compare(0, voxPrefix.size(), voxPrefix) == 0) {
                    nm = nm.substr(voxPrefix.size());
                }

                bool isFunc = false;
                
                // 1) ?
                if (_functionSignatures.count(nm) > 0) {
                    isFunc = true;
                }
                // 2) ?findSignatureList 1A6
                else if (findSignatureList(nm) != nullptr) {
                    isFunc = true;
                }
                // 3) ??using Code; ?range?
                else {
                    for (const auto& ns : _importAllNs) {
                        if (_functionSignatures.count(ns + "::" + nm) > 0) {
                            isFunc = true;
                            break;
                        }
                    }
                    // ?from X using fn; 
                    if (!isFunc) {
                        auto fit = _fromImportedNames.find(nm);
                        if (fit != _fromImportedNames.end()) {
                            for (const auto& ns : fit->second) {
                                if (_functionSignatures.count(ns + "::" + nm) > 0) {
                                    isFunc = true;
                                    break;
                                }
                            }
                        }
                    }
                }

                // 4) ?:: ?. ?
                if (!isFunc && (nm.find("::") != std::string::npos || nm.find('.') != std::string::npos)) {
                    isFunc = true;
                }

                // ??
                //   ?/ ?_functionSignatures["get"] ?
                //   ?_functionSignatures["vox_mod_X::get"] ?
                if (!isFunc) {
                    for (const auto& kv : _functionSignatures) {
                        std::string last = kv.first;
                        auto p1 = last.rfind("::");
                        if (p1 != std::string::npos) last = last.substr(p1 + 2);
                        auto p2 = last.rfind('.');
                        if (p2 != std::string::npos) last = last.substr(p2 + 1);
                        if (last == nm) {
                            isFunc = true;
                            break;
                        }
                    }
                }

                // ??
                if (!isFunc) {
                    call->userInvoke = true;
                }
            }
            resolveCallParams(*call);
        } else if (auto nn = std::dynamic_pointer_cast<NewNode>(node)){
            resolveNewParams(*nn);
        }
        for (const auto& child : getChildren(node)){
            resolveCalls(child);
        }
    }

    // ?new ?
    // ?
    //   1. 1171?
    //   2. ?
    //   3. ?
    //   4. ?
    // ?checkTypes=false ???/ ?/ ?/ variadic?
    //   ???no matching constructor?
    const std::vector<Param>* selectNewSignature(NewNode& nn, bool checkTypes = true) {
        std::string cls = nn.className;

        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) {
            cls = cls.substr(0, ltPos);
        }

        const auto* sigsPtr = findSignatureList(cls);
        if (!sigsPtr || sigsPtr->empty()) {
            return nullptr;
        }

        const auto& allSigs = *sigsPtr;

        const std::vector<Param>* best = nullptr;
        int bestScore = INT_MAX;

        for (const auto& sig : allSigs) {
            std::map<std::string, AstNodePtr> named;
            std::vector<AstNodePtr> positional;

            bool invalid = false;

            // ?
            for (const auto& arg : nn.args) {
                if (auto na = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                    if (named.count(na->name)) {
                        invalid = true;
                        break;
                    }
                    named[na->name] = na->value;
                } else {
                    positional.push_back(arg);
                }
            }

            if (invalid) continue;

            // 
            std::map<std::string, std::size_t> paramIndex;
            for (std::size_t i = 0; i < sig.size(); ++i) {
                paramIndex[sig[i].name] = i;
            }

            for (const auto& item : named) {
                if (!paramIndex.count(item.first)) {
                    invalid = true;
                    break;
                }

                // ?variadic ?
                if (sig[paramIndex[item.first]].isVariadic) {
                    invalid = true;
                    break;
                }
            }

            if (invalid) continue;

            std::vector<AstNodePtr> bound(sig.size());
            std::vector<bool> supplied(sig.size(), false);

            // 11?
            for (const auto& item : named) {
                std::size_t index = paramIndex[item.first];
                bound[index] = item.second;
                supplied[index] = true;
            }

            // 1?
            // ?
            std::size_t positionalIndex = 0;

            for (std::size_t pi = 0; pi < sig.size(); ++pi) {
                const Param& p = sig[pi];

                if (p.isVariadic) {
                    while (positionalIndex < positional.size()) {
                        positionalIndex++;
                    }
                    continue;
                }

                if (supplied[pi]) {
                    continue;
                }

                if (positionalIndex < positional.size()) {
                    bound[pi] = positional[positionalIndex++];
                    supplied[pi] = true;
                }
            }

            // ?
            if (positionalIndex < positional.size()) {
                continue;
            }

            int score = 0;

            // ?
            for (std::size_t pi = 0; pi < sig.size(); ++pi) {
                const Param& p = sig[pi];

                if (p.isVariadic) {
                    continue;
                }

                if (!supplied[pi]) {
                    if (!p.defaultValue) {
                        invalid = true;
                        break;
                    }

                    // ?
                    score += 10;
                    continue;
                }

                std::string actual = inferExprType(bound[pi]);
                std::string expected = p.type;

                bool compatible = isAssignable(actual, expected);
                if (p.isRef) {
                    if (auto ra = std::dynamic_pointer_cast<RefArgNode>(bound[pi])) {
                        actual = refArgumentTargetType(ra->target);
                    }
                    compatible = isRefAssignable(actual, expected);
                }
                if (checkTypes && !compatible) {
                    invalid = true;
                    break;
                }

                // ?
                if (actual != expected) {
                    score += 1;
                }
            }

            if (invalid) continue;

            if (!best || score < bestScore) {
                best = &sig;
                bestScore = score;
            }
        }

        return best;
    }

    // Validate calls on class instances. `Class(...)` is constructor shorthand
    // (a NewNode), while an expression/variable of class type uses `_call_`.
    void checkClassCallInvocation(CallNode& call, VariableNode& callee,
                                  const std::string& varType){
        std::string clsName = varType;
        while (!clsName.empty() && (clsName.back() == '?' || clsName.back() == '&'))
            clsName.pop_back();
        if (clsName.rfind("weak ", 0) == 0) clsName = clsName.substr(5);
        clsName = lastTypeSegment(clsName);
        auto dot = clsName.rfind('.');
        if (dot != std::string::npos) clsName = clsName.substr(dot + 1);
        if (clsName.empty() || !_knownClasses.count(clsName)) return;

        const std::vector<std::vector<Param>>* sigs = nullptr;
        std::string sigName;
        std::string cur = clsName;
        std::set<std::string> seen;
        for (int depth = 0; depth < 16 && seen.insert(cur).second; ++depth) {
            std::string candidate = cur + "._call_";
            const auto* found = findSignatureList(candidate);
            if (found && !found->empty()) {
                sigs = found;
                sigName = candidate;
                break;
            }
            auto bit = _classBaseMap.find(cur);
            if (bit == _classBaseMap.end()) break;
            std::string base = bit->second;
            auto lt = base.find('<');
            if (lt != std::string::npos) base = base.substr(0, lt);
            base = lastTypeSegment(base);
            auto dp = base.rfind('.');
            if (dp != std::string::npos) base = base.substr(dp + 1);
            cur = base;
        }

        std::string shownVar = callee.name;
        if (shownVar.rfind("vox_g_", 0) == 0) shownVar = shownVar.substr(6);
        int ccol = callee.col > 0 ? callee.col : call.col;
        int clen = std::max(1, static_cast<int>(shownVar.size()));

        if (!sigs) {
            // If the magic method is inherited but its signature list is not
            // indexed under the short name, do not reject a valid call.
            if (classHasMagic(clsName, "_call_")) return;
            throwAtPos(EX_TYPE,
                "class '" + displayTypeName(varType) +
                "' has no '_call_' method, so '" + shownVar + "' cannot be called",
                call.line, ccol, clen);
        }

        NewNode probe(sigName, call.args, call.line);
        if (!selectNewSignature(probe)) {
            throwAtPos(EX_ARGUMENT,
                "no matching '_call_' overload for '" + displayTypeName(varType) +
                "' with the supplied arguments",
                call.line, ccol, clen);
        }
        // Normalize defaults/named arguments exactly like a method call.
        resolveNewParams(probe);
        call.args = probe.args;
    }

    void resolveNewParams(NewNode& nn){
        // ??
        //   ?window.ui.Button ?extension.ui.Button ?
        std::string cls = nn.className;
        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) cls = cls.substr(0, ltPos);
        const std::string shownClass = displayTypeName(cls);

        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(cls);
        if (!sigsPtr) return;   // ?fallback
        const auto& allSigs = *sigsPtr;

        // ?X111621171?
        std::size_t posCount = 0;
        bool hasNamed = false;
        for (const auto& a : nn.args){
            if (std::dynamic_pointer_cast<NamedArgNode>(a)) hasNamed = true;
            else posCount++;
        }

        // ??
        const std::vector<Param>* matched = selectNewSignature(nn);
        if (!matched) {
            return;
        }

        const std::vector<Param>& params = *matched;

        // ?variadic ??
        if (!hasNamed){
            bool hasVariadic = false;
            for (const auto& p : params){
                if (p.isVariadic){ hasVariadic = true; break; }
            }
            if (!hasVariadic && posCount == params.size()) return;
        }

        std::map<std::string, AstNodePtr> named;
        std::vector<AstNodePtr> positional;
        for (const auto& a : nn.args){
            if (auto na = std::dynamic_pointer_cast<NamedArgNode>(a)){
                named[na->name] = na->value;
            } else {
                positional.push_back(a);
            }
        }

        std::vector<std::vector<AstNodePtr>> argLists(params.size());
        std::size_t posIdx = 0;

        for (std::size_t pi = 0; pi < params.size(); ++pi){
            const Param& p = params[pi];
            auto nit = named.find(p.name);
            bool hasNamedVal = (nit != named.end());

            if (p.isVariadic){
                while (posIdx < positional.size()){
                    argLists[pi].push_back(positional[posIdx++]);
                }
                continue;
            }

            if (p.isPosOnly){
                if (hasNamedVal){
                    throwAtLine(EX_ARGUMENT,
                        "'" + shownClass + "' parameter '" + p.name
                        + "' is positional-only (before '/')",
                        nn.line);
                }
                if (posIdx < positional.size()){
                    argLists[pi].push_back(positional[posIdx++]);
                } else if (p.defaultValue){
                    argLists[pi].push_back(p.defaultValue);
                } else {
                    throwAtLine(EX_ARGUMENT,
                        "'" + shownClass + "' missing required argument '" + p.name + "'",
                        nn.line);
                }
                continue;
            }

            if (p.isKwOnly){
                if (hasNamedVal){
                    argLists[pi].push_back(nit->second);
                } else if (p.defaultValue){
                    argLists[pi].push_back(p.defaultValue);
                } else {
                    throwAtLine(EX_ARGUMENT,
                        "'" + shownClass + "' missing required keyword-only argument '"
                        + p.name + "' (after '*')",
                        nn.line);
                }
                continue;
            }

            // positional-or-keyword
            if (hasNamedVal){
                argLists[pi].push_back(nit->second);
            } else if (posIdx < positional.size()){
                argLists[pi].push_back(positional[posIdx++]);
            } else if (p.defaultValue){
                argLists[pi].push_back(p.defaultValue);
            } else {
                throwAtLine(EX_ARGUMENT,
                    "'" + shownClass + "' missing required argument '" + p.name + "'",
                    nn.line);
            }
        }

        std::vector<AstNodePtr> finalArgs;
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (!params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }

        for (std::size_t i = 0; i < finalArgs.size() && i < params.size(); ++i) {
            std::string exp = params[i].type;
            std::string act = inferExprType(finalArgs[i]);
            
            // ?
            if (act == "any" && exp != "any" && exp != "?") {
                if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                    finalArgs[i] = std::make_shared<CastNode>(exp, finalArgs[i], nullptr, nn.line);
                }
            }
            // 
            propagateListLiteralType(finalArgs[i], exp);
        }

        for (std::size_t i = 0; i < finalArgs.size() && i < params.size(); ++i) {
            propagateListLiteralType(finalArgs[i], params[i].type);
            
            // ?ny -> ?
            std::string exp = params[i].type;
            std::string act = inferExprType(finalArgs[i]);
            if (act == "any" && exp != "any" && exp != "?") {
                if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                    finalArgs[i] = std::make_shared<CastNode>(exp, finalArgs[i], nullptr, nn.line);
                }
            }
        }
        nn.args = finalArgs;
    }

    // ??variadic ?
    //   1) ?List ???
    //   2) variadic ?NullNode ??explicitType?`vox::Any()` ?`{}`?
    void processVariadicCalls(CallNode& call){
        std::string name;

        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            AstNodePtr obj = m->object;
            while (auto mm = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
                obj = mm->object;
            }
            if (std::dynamic_pointer_cast<SelfNode>(obj)) return;   // self ?
            std::string cls = inferReceiverClass(m->object);
            if (cls.empty()) return;
            name = cls + "." + m->member;
        } else {
            name = callCalleeName(call.callee);
            if (name.empty()) return;
        }

        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(name);
        if (!sigsPtr) return;
        const auto& allSigs = *sigsPtr;

        // ?variadic ?
        for (const auto& sig : allSigs){
            std::size_t varIdx = (std::size_t)-1;
            for (std::size_t i = 0; i < sig.size(); ++i){
                if (sig[i].isVariadic){ varIdx = i; break; }
            }
            if (varIdx == (std::size_t)-1) continue;

            // ??1?variadic?List ???
            if (sig.size() == 1 && varIdx == 0 && call.args.size() == 1){
                if (std::dynamic_pointer_cast<ListLiteralNode>(call.args[0])){
                    call.expandSingleListAsVariadic = true;
                }
            }

            // ??2iadic ?NullNode ??explicitType
            std::string varType = sig[varIdx].type;
            for (std::size_t j = varIdx; j < call.args.size(); ++j){
                if (auto nn = std::dynamic_pointer_cast<NullNode>(call.args[j])){
                    if (nn->explicitType.empty()){
                        nn->explicitType = varType;
                    }
                }
            }
            return;
        }
    }

    // ?_functionReturnTypes ?findSignatureList
    std::string findReturnType(const std::string& name) const {
        // 1) ?
        auto it = _functionReturnTypes.find(name);
        if (it != _functionReturnTypes.end()) return it->second;

        // 2) "a.b" ?a::b ?alias ?
        auto dotPos = name.rfind('.');
        if (dotPos != std::string::npos) {
            std::string obj = name.substr(0, dotPos);
            std::string mem = name.substr(dotPos + 1);

            // 2a) alias ?
            auto aliasIt = _namespaceAliases.find(obj);
            if (aliasIt != _namespaceAliases.end()) {
                auto it2 = _functionReturnTypes.find(aliasIt->second + "::" + mem);
                if (it2 != _functionReturnTypes.end()) return it2->second;
            }

            // 2b) ?a::b
            auto it2 = _functionReturnTypes.find(obj + "::" + mem);
            if (it2 != _functionReturnTypes.end()) return it2->second;

            // 2c) ?"::" ?
            auto nsPos = obj.rfind("::");
            if (nsPos != std::string::npos) {
                std::string shortObj = obj.substr(nsPos + 2);
                auto it3 = _functionReturnTypes.find(shortObj + "." + mem);
                if (it3 != _functionReturnTypes.end()) return it3->second;
                auto it4 = _functionReturnTypes.find(shortObj + "::" + mem);
                if (it4 != _functionReturnTypes.end()) return it4->second;
            }

            // ?2d) obj ???_classToNamespace ?
            if (obj.find("::") == std::string::npos){
                auto cit = _classToNamespace.find(obj);
                if (cit != _classToNamespace.end()){
                    for (const auto& ns : cit->second){
                        if (ns.empty()) continue;
                        auto itX = _functionReturnTypes.find(ns + "::" + obj + "." + mem);
                        if (itX != _functionReturnTypes.end()) return itX->second;
                    }
                }
            }
        }

        // 3) ?:: ?
        auto nsPos = name.rfind("::");
        if (nsPos != std::string::npos) {
            auto it5 = _functionReturnTypes.find(name.substr(nsPos + 2));
            if (it5 != _functionReturnTypes.end()) return it5->second;
        }

        // ?4) ?
        {
            // ?'.'?
            auto dotPos = name.rfind('.');
            if (dotPos != std::string::npos){
                std::string mem = name.substr(dotPos + 1);
                std::string suffix = "." + mem;
                for (const auto& kv : _functionReturnTypes){
                    const std::string& k = kv.first;
                    if (k.size() >= suffix.size() &&
                        k.compare(k.size() - suffix.size(), suffix.size(), suffix) == 0){
                        return kv.second;
                    }
                }
            }
        }

        return "";
    }

    // ?_functionSignatures ?
    //   1) ?
    //   2) ?namespace ?vox_mod_Code::Debug.log" ?"Debug.log"?
    const std::vector<std::vector<Param>>* findSignatureList(const std::string& name) const {
        // 1) ?
        auto it = _functionSignatures.find(name);
        if (it != _functionSignatures.end() && !it->second.empty()) return &it->second;

        // ?1.5) ?name ?'.' ?"::" ?
        if (name.find('.') != std::string::npos){
            std::string asColon;
            for (char c : name){
                if (c == '.') asColon += "::";
                else          asColon += c;
            }
            if (asColon != name){
                auto it15 = _functionSignatures.find(asColon);
                if (it15 != _functionSignatures.end() && !it15->second.empty())
                    return &it15->second;
            }
        }

        // ?2') ?
        auto dotPos = name.rfind('.');
        if (dotPos != std::string::npos){
            std::string cls = name.substr(0, dotPos);
            std::string mem = name.substr(dotPos + 1);
            std::string suffix = "::" + cls + "::" + mem;
            for (const auto& kv : _functionSignatures){
                if (kv.second.empty()) continue;
                if (kv.first.size() >= suffix.size() &&
                    kv.first.compare(kv.first.size() - suffix.size(),
                                    suffix.size(), suffix) == 0){
                    return &kv.second;
                }
            }
        }

        // 4) 11?
        {
            auto nsPos = name.rfind("::");
            if (nsPos != std::string::npos){
                std::string shortName = name.substr(nsPos + 2);
                auto it4 = _functionSignatures.find(shortName);
                if (it4 != _functionSignatures.end() && !it4->second.empty())
                    return &it4->second;
            }
        }

        // ?6) ?
        {
            // ??name ?::?
            //   ??
            if (name.find("::") != std::string::npos) return nullptr;

            // ?'.' ?
            if (name.find('.') != std::string::npos) {
                return nullptr;
            }

            std::string nameLast = name;
            auto nameColon = nameLast.rfind("::");
            if (nameColon != std::string::npos) nameLast = nameLast.substr(nameColon + 2);

            for (const auto& kv : _functionSignatures) {
                if (kv.second.empty()) continue;
                if (kv.first.find('.') != std::string::npos) continue;
                std::string last = kv.first;
                auto p1 = last.rfind("::");
                if (p1 != std::string::npos) last = last.substr(p1 + 2);
                if (last == nameLast) return &kv.second;
            }
        }
        
        return nullptr;
    }

    // ---------- 7E?----------
    void resolveCallParams(CallNode& call){
        if (call.resolvedParams) return; // ?
        if (!call.templateArgs.empty()) return;

        std::string name;
        // ??inferReceiverClass?
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            std::string cls = inferReceiverClass(m->object);
            if (!cls.empty()) {
                name = cls + "." + m->member;
            } else {
                name = callCalleeName(call.callee);
            }
        } else {
            name = callCalleeName(call.callee);
        }

        if (name.empty()) return;

        const std::string shownName = displayCallName(name);
        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(name);
        if (!sigsPtr) return;  // ?typeCheckExpr ?

        // ?17?
        call.resolvedParams = true;

        const auto& allSigs = *sigsPtr;
        if (allSigs.empty()){ return; }

        // 1. ?
        std::size_t posCount = 0;
        bool hasNamed = false;
        for (const auto& a : call.args){
            if (std::dynamic_pointer_cast<NamedArgNode>(a)) hasNamed = true;
            else posCount++;
        }

        // 2. ?
        const std::vector<Param>* matched = nullptr;

        if (hasNamed){
            // ?
            // ?
            //
            // ?selectNewSignature?
            // ?NewNode ?AST?
            NewNode probe(name, call.args, call.line);
            matched = selectNewSignature(probe);

            if (!matched){
                throwAtLine(
                    EX_ARGUMENT,
                    "no matching overload for '" + shownName +
                    "' with the supplied arguments",
                    call.line
                );
            }
        } else {
            for (const auto& sig : allSigs){
                if (sig.size() == posCount){
                    matched = &sig;
                    break;
                }
            }
            if (!matched){
                for (const auto& sig : allSigs){
                    std::size_t sMin = 0, sMax = 0;
                    bool hasVar = false;
                    for (const auto& p : sig){
                        if (p.isVariadic){ hasVar = true; continue; }
                        sMax++;
                        if (!p.defaultValue) sMin++;
                    }
                    if (hasVar) sMax = SIZE_MAX;
                    if (posCount >= sMin && posCount <= sMax){
                        matched = &sig;
                        break;
                    }
                }
            }
            if (!matched){
                for (const auto& sig : allSigs){
                    for (const auto& p : sig){
                        if (p.isVariadic){ matched = &sig; break; }
                    }
                    if (matched) break;
                }
            }
        }
        if (!matched){ return; }
        const std::vector<Param>& params = *matched;

        // 3. ?
        std::size_t variadicIdx = (std::size_t)-1;
        bool allFixedHaveDefaults = true;
        for (std::size_t i = 0; i < params.size(); ++i){
            if (params[i].isVariadic){
                variadicIdx = i;
            } else if (!params[i].defaultValue){
                allFixedHaveDefaults = false;
            }
        }

        // 4. ?1kA?
        if (!hasNamed && variadicIdx == (std::size_t)-1 && posCount == params.size()){
            for (std::size_t i = 0; i < call.args.size() && i < params.size(); ++i) {
                // (1) ?
                propagateListLiteralType(call.args[i], params[i].type);
                
                // (2) ?any -> 7?
                std::string act = inferExprType(call.args[i]);
                std::string exp = params[i].type;
                if (act == "any" && exp != "any" && exp != "?") {
                    if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                        call.args[i] = std::make_shared<CastNode>(exp, call.args[i], nullptr, call.line);
                    }
                }
            }
            return;
        }

        // 5. 17?/ ?
        std::map<std::string, AstNodePtr> named;
        std::vector<AstNodePtr> positional;
        for (const auto& a : call.args){
            if (auto na = std::dynamic_pointer_cast<NamedArgNode>(a)){
                named[na->name] = na->value;
            } else {
                positional.push_back(a);
            }
        }

        // 6. Debug.log ?
        if (allFixedHaveDefaults && variadicIdx != (std::size_t)-1 && !hasNamed){
            std::vector<std::vector<AstNodePtr>> argLists(params.size());
            for (const auto& p : positional){
                argLists[variadicIdx].push_back(p);
            }
            for (std::size_t pi = 0; pi < params.size(); ++pi){
                if (pi == variadicIdx) continue;
                if (params[pi].defaultValue){
                    argLists[pi].push_back(params[pi].defaultValue);
                }
            }
            std::vector<AstNodePtr> finalArgs;
            // ?
            for (std::size_t pi = 0; pi < params.size(); ++pi){
                if (params[pi].isVariadic) continue;
                for (const auto& a : argLists[pi]) {
                    if (params[pi].type == "char") {
                        finalArgs.push_back(std::make_shared<CastNode>("char", a, nullptr, call.line));
                    } else {
                        finalArgs.push_back(a);
                    }
                }
            }
            // ?
            for (std::size_t pi = 0; pi < params.size(); ++pi){
                if (!params[pi].isVariadic) continue;
                for (const auto& a : argLists[pi]) {
                    finalArgs.push_back(a);
                }
            }
            call.args = finalArgs;
            return;
        }

        // 7. ?/ ?/ ?
        std::vector<std::vector<AstNodePtr>> argLists(params.size());
        std::size_t posIdx = 0;

        for (std::size_t pi = 0; pi < params.size(); ++pi){
            const Param& p = params[pi];
            auto nit = named.find(p.name);
            bool hasNamedVal = (nit != named.end());

            if (p.isVariadic){
                while (posIdx < positional.size()){
                    argLists[pi].push_back(positional[posIdx++]);
                }
                continue;
            }
            if (p.isPosOnly){
                if (hasNamedVal) throwAtLine(EX_ARGUMENT, "'" + shownName + "' parameter '" + p.name + "' is positional-only", call.line);
                if (posIdx < positional.size()) argLists[pi].push_back(positional[posIdx++]);
                else if (p.defaultValue) argLists[pi].push_back(p.defaultValue);
                else throwAtLine(EX_ARGUMENT, "'" + shownName + "' missing required argument '" + p.name + "'", call.line);
                continue;
            }
            if (p.isKwOnly){
                if (hasNamedVal) argLists[pi].push_back(nit->second);
                else if (p.defaultValue) argLists[pi].push_back(p.defaultValue);
                else throwAtLine(EX_ARGUMENT, "'" + shownName + "' missing required kw-only argument '" + p.name + "'", call.line);
                continue;
            }
            if (hasNamedVal) argLists[pi].push_back(nit->second);
            else if (posIdx < positional.size()) argLists[pi].push_back(positional[posIdx++]);
            else if (p.defaultValue) argLists[pi].push_back(p.defaultValue);
            else throwAtLine(EX_ARGUMENT, "'" + shownName + "' missing required argument '" + p.name + "'", call.line);
        }

        // 8. ?
        std::vector<AstNodePtr> finalArgs;
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (!params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }

        // 9. ??
        for (std::size_t i = 0; i < finalArgs.size() && i < params.size(); ++i) {
            std::string exp = params[i].type;
            std::string act = inferExprType(finalArgs[i]);
            
            // ?
            {
                std::string shortExp = lastTypeSegment(exp);
                std::string shortAct = lastTypeSegment(act);
                auto dotE = shortExp.rfind('.'); if (dotE != std::string::npos) shortExp = shortExp.substr(dotE + 1);
                auto dotA = shortAct.rfind('.'); if (dotA != std::string::npos) shortAct = shortAct.substr(dotA + 1);
                if (vox_is_shared_owned(shortExp) && !vox_is_shared_owned(shortAct) &&
                    act != "?" && exp != act &&
                    (_knownClasses.count(shortAct) || _classToNamespace.count(shortAct))) {
                    std::string fullAct = shortAct;
                    auto nsIt = _classToNamespace.find(shortAct);
                    if (nsIt != _classToNamespace.end()) {
                        for (const auto& ns : nsIt->second) {
                            if (!ns.empty()) { fullAct = ns + "::" + shortAct; break; }
                        }
                    }
                    finalArgs[i] = std::make_shared<CallNode>(
                        std::make_shared<VariableNode>("std::make_shared<" + fullAct + ">"),
                        std::vector<AstNodePtr>{ finalArgs[i] }, call.line);
                }
            }
            if (vox_abstract_classes().count(exp) > 0 && exp != act && act != "?") {
                std::string shortAct = lastTypeSegment(act);
                auto callNode = std::make_shared<CallNode>(
                    std::make_shared<VariableNode>("std::make_shared<" + shortAct + ">"),
                    std::vector<AstNodePtr>{ finalArgs[i] },
                    call.line
                );
                finalArgs[i] = callNode; 
            }
            // ?
            else if (act == "any" && exp != "any" && exp != "?") {
                if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                    // ??add ?List ?
                    if (name != "add" || !(isIntegerType(exp) || exp == "string")) {
                        finalArgs[i] = std::make_shared<CastNode>(exp, finalArgs[i], nullptr, call.line);
                    }
                }
            }

            // ?
            propagateListLiteralType(finalArgs[i], exp);
        }

        // ??any 11?optional E?null ?
        for (std::size_t i = 0; i < finalArgs.size(); ++i) {
            bool isAny = false;
            if (i < params.size()) {
                if (params[i].type == "any") isAny = true;
                if (params[i].isVariadic) isAny = true;
            } else if (!params.empty() && params.back().isVariadic) {
                isAny = true;
            }
            if (isAny) {
                if (auto v = std::dynamic_pointer_cast<VariableNode>(finalArgs[i])) {
                    if (v->isOptionalLoopVar) v->forceNoDeref = true;
                }
            }
        }

        call.args = finalArgs;
        call.autoBoxArgs.assign(finalArgs.size(), false); // ?
    }

    // ================== ?==================

    std::string lookupVarType(const std::string& name) const {
        // ??"vox_g_screen1" ?"screen1"
        std::string nm = name;
        static const std::string voxPrefix = "vox_g_";
        if (nm.size() > voxPrefix.size() &&
            nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
            nm = nm.substr(voxPrefix.size());
        }

        for (auto it = _typeScopeStack.rbegin(); it != _typeScopeStack.rend(); ++it){
            auto f = it->find(nm);
            if (f != it->end()) return f->second;
        }
        return "?";
    }

    bool lookupAccessorBinding(const std::string& nameIn, VarAccessBinding& out) const {
        std::string nm = nameIn;
        static const std::string voxPrefix = "vox_g_";
        if (nm.size() > voxPrefix.size() &&
            nm.compare(0, voxPrefix.size(), voxPrefix) == 0) {
            nm = nm.substr(voxPrefix.size());
        }
        for (auto it = _accessorScopeStack.rbegin(); it != _accessorScopeStack.rend(); ++it) {
            auto f = it->find(nm);
            if (f != it->end()) { out = f->second; return true; }
        }
        return false;
    }

    bool lookupClassAccessorBinding(const std::string& typeName, const std::string& field, VarAccessBinding& out) const {
        std::string cls = typeName;
        while (!cls.empty() && (cls.back() == '?' || cls.back() == '&')) cls.pop_back();
        if (cls.rfind("weak ", 0) == 0) cls = cls.substr(5);
        const std::size_t lt = cls.find('<');
        if (lt != std::string::npos) cls = cls.substr(0, lt);
        cls = lastTypeSegment(cls);
        std::set<std::string> seen;
        while (!cls.empty() && seen.insert(cls).second) {
            auto it = _classFieldAccessors.find(cls);
            if (it != _classFieldAccessors.end()) {
                auto f = it->second.find(field);
                if (f != it->second.end()) { out = f->second; return true; }
            }
            auto base = _classBaseMap.find(cls);
            if (base == _classBaseMap.end()) break;
            std::string b = base->second;
            const std::size_t blt = b.find('<');
            if (blt != std::string::npos) b = b.substr(0, blt);
            cls = lastTypeSegment(b);
        }
        return false;
    }

    // ??null
    bool isNullSafeType(const std::string& t) const {
        if (t.empty() || t == "?" || t == "any") return true;
        if (t.rfind("weak ", 0) == 0) return true;      // weak ?
        if (!t.empty() && t.back() == '?') return true; // T? ?

        // t/Dict/Task/Reactive/Any?
        if (t.find('<') != std::string::npos) return true;

        // ?
        if (t.find('(') != std::string::npos) return true;

        // 71?
        std::string shortN = lastTypeSegment(t);

        // 71?
        if (t == "int" || t == "bool" || t == "char" || t == "string" ||
            t == "float" || t == "double" || t == "void" ||
            t == "int8"  || t == "int16"  || t == "int32"  || t == "int64" ||
            t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64" ||
            t == "byte") {
            return false;
        }

        // ?/ ?/ ?/ ?/ ?shared_ptr?
        if (_knownClasses.count(shortN) || _knownInterfaces.count(shortN) ||
            _knownEnums.count(shortN)  || _knownExceptions.count(shortN) ||
            _templateParams.count(shortN)) {
            return true;
        }

        //  "unknown type"
        return true;
    }

    bool isConstVar(const std::string& name) const {
        std::string nm = name;
        static const std::string voxPrefix = "vox_g_";
        if (nm.size() > voxPrefix.size() &&
            nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
            nm = nm.substr(voxPrefix.size());
        }

        for (auto it = _constScopeStack.rbegin(); it != _constScopeStack.rend(); ++it){
            if (it->count(nm)) return true;
        }
        return false;
    }

    static bool isIntegerType(const std::string& t){
        return t == "int"
            || t == "byte"
            || t == "int8"  || t == "int16"  || t == "int32"  || t == "int64"
            || t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64";
    }
    // Return the compile-time value of an integer literal (including -N / +N).
    // Used to keep out-of-range literals from turning into C++ narrowing
    // warnings or silent wrap-around in generated code.
    static bool integerLiteralValue(const AstNodePtr& node, int64_t& out){
        if (!node) return false;
        if (auto n = std::dynamic_pointer_cast<NumberNode>(node)){
            out = n->value;
            return true;
        }
        if (auto u = std::dynamic_pointer_cast<UnaryNode>(node)){
            if (u->op == TokenType::Sub || u->op == TokenType::Plus){
                int64_t inner = 0;
                if (integerLiteralValue(u->operand, inner)){
                    out = (u->op == TokenType::Sub) ? -inner : inner;
                    return true;
                }
            }
        }
        return false;
    }
    static bool integerLiteralFitsType(const AstNodePtr& node,
                                       const std::string& rawExpected){
        std::string e = rawExpected;
        if (!e.empty() && e.back() == '?') e.pop_back();
        if (e == "int") e = "int32";
        if (e == "byte") e = "uint8";
        int64_t v = 0;
        if (!integerLiteralValue(node, v)) return true;
        if (e == "int8")   return v >= -128 && v <= 127;
        if (e == "int16")  return v >= -32768 && v <= 32767;
        if (e == "int32")  return v >= INT32_MIN && v <= INT32_MAX;
        if (e == "int64")  return true;
        if (e == "uint8")  return v >= 0 && v <= 255;
        if (e == "uint16") return v >= 0 && v <= 65535;
        if (e == "uint32") return v >= 0 && v <= 4294967295LL;
        if (e == "uint64") return v >= 0;
        return true;
    }
    static std::string integerTypeRangeText(const std::string& rawExpected){
        std::string e = rawExpected;
        if (!e.empty() && e.back() == '?') e.pop_back();
        if (e == "int") e = "int32";
        if (e == "byte") e = "uint8";
        if (e == "int8")   return "-128..127";
        if (e == "int16")  return "-32768..32767";
        if (e == "int32")  return "-2147483648..2147483647";
        if (e == "uint8")  return "0..255";
        if (e == "uint16") return "0..65535";
        if (e == "uint32") return "0..4294967295";
        if (e == "uint64") return "0..18446744073709551615";
        return "";
    }
    static int integerRank(const std::string& t){
        if (t == "uint64") return 9;
        if (t == "int64")  return 8;
        if (t == "uint32") return 7;
        if (t == "int32")  return 6;
        if (t == "uint16") return 5;
        if (t == "int16")  return 4;
        if (t == "byte")   return 3;    // ?uint8 ?
        if (t == "uint8")  return 3;
        if (t == "int8")   return 2;
        if (t == "int")    return 1;
        return 0;
    }
    static std::string widerInteger(const std::string& a, const std::string& b){
        return integerRank(a) >= integerRank(b) ? a : b;
    }

    std::string lookupImportedVarType(const std::string& name) const {
        for (const auto& kv : _importedNsNodes) {
            if (!kv.second) continue;
            for (const auto& stmt : kv.second->statements) {
                auto vd = std::dynamic_pointer_cast<VariableDeclNode>(stmt);
                if (!vd) continue;
                for (const auto& n : vd->names) {
                    if (n == name) return vd->typeName;
                }
            }
        }
        return "";
    }

    std::string inferExprType(const AstNodePtr& node){
        if (!node) return "?";
        if (std::dynamic_pointer_cast<DeleteNode>(node)) return "void";
        if (auto sn = std::dynamic_pointer_cast<SelfSharedNode>(node))
            return sn->appendSelf ? _currentAppendHostClass : _currentClassName;

        // ?OptUnwrapNode ?= ?'?'
        //   codegen ?vox::vox_opt_get(...)?
        //   ?`string s = ing?;` ?
        if (auto n = std::dynamic_pointer_cast<OptUnwrapNode>(node)){
            std::string t = inferExprType(n->inner);
            if (t.size() > 1 && t.back() == '?') t.pop_back();
            return t;
        }

        if (auto n = std::dynamic_pointer_cast<AwaitNode>(node)){
            std::string t = inferExprType(n->expr);
            size_t tPos = t.find("Task<");
            if (tPos != std::string::npos) {
                size_t start = tPos + 5;
                size_t end = t.find_last_of('>');
                if (end > start) {
                    return t.substr(start, end - start);
                }
            }
            return "?";
        }

        // ??= sult?
        if (auto n = std::dynamic_pointer_cast<DeclExprNode>(node)){
            if (!n->resultType.empty()) return n->resultType;
            return inferExprType(n->result);
        }
        
        // ?Reactive?
        if (auto n = std::dynamic_pointer_cast<VariableNode>(node)) {
            std::string t = unwrapReactive(lookupVarType(n->name));
            if (t.empty() || t == "?") {
                // ?
                auto pit = _parseVarTypes.find(n->name);
                if (pit != _parseVarTypes.end()) t = pit->second;
            }
            if (t.empty()) t = "?";     // ???
            return t;
        }
        if (auto n = std::dynamic_pointer_cast<RefArgNode>(node)){
            if (n->isCallArgument) return "?";
            std::string targetType = inferExprType(n->target);
            if (targetType.empty() || targetType == "?") return "?";
            return "vox_mod_Code_point::Point<" + targetType + ">";
        }
        if (std::dynamic_pointer_cast<NumberNode>(node)) return "int";
        if (std::dynamic_pointer_cast<BoolNode>(node))   return "bool";
        if (std::dynamic_pointer_cast<FloatNode>(node))  return std::dynamic_pointer_cast<FloatNode>(node)->isFloat32 ? "float" : "double";
        if (std::dynamic_pointer_cast<StringNode>(node)) return "string";
        if (std::dynamic_pointer_cast<CharNode>(node))   return "char";
        if (std::dynamic_pointer_cast<TypeofNode>(node)) return "string";   // ?typeof ?string
        if (auto n = std::dynamic_pointer_cast<LambdaNode>(node)){
        std::string sig = n->returnType + "(";
        for (std::size_t i = 0; i < n->params.size(); ++i){
            if (i > 0) sig += ", ";
                sig += n->params[i].type;
            }
            sig += ")";
            return sig;
        }
        if (auto n = std::dynamic_pointer_cast<TupleNode>(node)) {
            std::string sig = "tuple<";
            for (std::size_t i = 0; i < n->items.size(); ++i) {
                if (i > 0) sig += ", ";
                sig += inferExprType(n->items[i]);
            }
            sig += ">";
            return sig;
        }
        if (auto uw = std::dynamic_pointer_cast<UnwrapNode>(node))
            return inferExprType(uw->expr);
        if (auto n = std::dynamic_pointer_cast<CastNode>(node))
            return n->targetType;
        if (auto n = std::dynamic_pointer_cast<NewNode>(node))
            return n->className;

        // ??self.y / obj.x?
        if (auto n = std::dynamic_pointer_cast<MemberAccessNode>(node)) {
            if (!n->object || n->namespaceAccess) {
                return "?";
            }

            std::string objectType;

            if (std::dynamic_pointer_cast<SelfNode>(n->object)) {
                objectType = _currentClassName;
            } else {
                objectType = inferExprType(n->object);
            }

            if (objectType.empty() || objectType == "?") {
                return "?";
            }

            while (!objectType.empty() && (objectType.back() == '?' || objectType.back() == '&')) {
                objectType.pop_back();
            }

            if (objectType.rfind("weak ", 0) == 0) {
                objectType = objectType.substr(5);
            }

            const std::size_t genericPos = objectType.find('<');
            if (genericPos != std::string::npos) {
                objectType = objectType.substr(0, genericPos);
            }

            if ((objectType == "any" || objectType == "VoxObject") && n->member == "value") return "any";
            const std::string className = lastTypeSegment(objectType);
            const auto classIt = _classFieldTypes.find(className);

            if (classIt == _classFieldTypes.end()) {
                return "?";
            }

            const auto fieldIt = classIt->second.find(n->member);

            if (fieldIt == classIt->second.end()) {
                return "?";
            }

            return fieldIt->second;
        }

        if (auto n = std::dynamic_pointer_cast<BinaryNode>(node)){
            switch (n->op){
            case TokenType::Less: case TokenType::Greater:
            case TokenType::LessEqual: case TokenType::GreaterEqual:
            case TokenType::EqualEqual: case TokenType::NotEqual:
            case TokenType::AmpAmp: case TokenType::PipePipe:
                return "bool";

            case TokenType::Plus: {
                std::string lt = inferExprType(n->left);
                std::string rt = inferExprType(n->right);
                if (isPointTypeName(lt) && isIntegerType(rt)) return lt;
                if (isIntegerType(lt) && isPointTypeName(rt)) return rt;
                if (lt == "string" || rt == "string") return "string";
                if (isNumericType(lt) && isNumericType(rt))
                    return widerNumeric(lt, rt);
                if (lt != "?" && rt != "?") {
                    // ?_add_?
                    if (!isNumericType(lt) && _knownClasses.count(lastTypeSegment(lt))) return lt;
                    if (!isNumericType(rt) && _knownClasses.count(lastTypeSegment(rt))) return rt;
                }
                return "?";
            }
            case TokenType::Sub: case TokenType::Mul: case TokenType::Div:
            case TokenType::Mod:
            case TokenType::Shl: case TokenType::Shr:
            case TokenType::Amp: case TokenType::Pipe: case TokenType::Caret: {
                std::string lt = inferExprType(n->left);
                std::string rt = inferExprType(n->right);
                if (isPointTypeName(lt) && n->op == TokenType::Sub) {
                    if (isPointTypeName(rt)) return "int64";
                    if (isIntegerType(rt)) return lt;
                }
                // ?
                if (n->op == TokenType::Shl || n->op == TokenType::Shr ||
                    n->op == TokenType::Amp || n->op == TokenType::Pipe ||
                    n->op == TokenType::Caret){
                    if (isIntegerType(lt) && isIntegerType(rt))
                        return widerInteger(lt, rt);
                    return "int";
                }
                if (isNumericType(lt) && isNumericType(rt))
                    return widerNumeric(lt, rt);
                if (lt != "?" && rt != "?") {
                    if (!isNumericType(lt) && _knownClasses.count(lastTypeSegment(lt))) return lt;
                    if (!isNumericType(rt) && _knownClasses.count(lastTypeSegment(rt))) return rt;
                }
                return "?";
            }
            default: return "?";
            }
        }

        // ?NullCoalesceNode ?
        if (auto n = std::dynamic_pointer_cast<NullCoalesceNode>(node)){
            std::string lt = inferExprType(n->left);
            // ???+ ?"?"?" ?
            if (lt.size() > 1 && lt.back() == '?'){
                return lt.substr(0, lt.size() - 1);
            }
            return lt;
        }

        if (auto n = std::dynamic_pointer_cast<UnaryNode>(node)){
            if (n->op == TokenType::Bang)  return "bool";
            if (n->op == TokenType::Tilde){
                std::string t = inferExprType(n->operand);
                if (isIntegerType(t)) return t;
                return "int";
            }
            if (auto n = std::dynamic_pointer_cast<PostIncrementNode>(node)){
                return inferExprType(n->target);   // i++ ?= i ?
            }
            if (n->op == TokenType::Sub || n->op == TokenType::Plus){
                return inferExprType(n->operand);     // <-- ?+/- ?
            }
            return inferExprType(n->operand);
        }

        if (auto n = std::dynamic_pointer_cast<CallNode>(node)){
            // Built-in Code.range()/rangeReverse() return FinalList<int>.
            if (callCalleeName(n->callee) == "range" ||
                callCalleeName(n->callee) == "rangeReverse") {
                return "FinalList<int>";
            }
            // ?Reactive 1??API
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                if (m->member == "onChange") return "int";
                if (m->member == "removeChange" ||
                    m->member == "offChange" ||
                    m->member == "clearChange") return "void";
            }
            // ?slice [a:b] ?== x ?
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                if (m->member == "slice") return inferExprType(m->object);
            }

            // Point<T> built-in methods.
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string recvType = inferExprType(m->object);
                if (isPointTypeName(recvType)){
                    if (m->member == "get") return pointElementType(recvType);
                    if (m->member == "getAddress") return "int64";
                    if (m->member == "isNull") return "bool";
                    if (m->member == "set") return "void";
                }
            }

            // ?sk.get() / Task.ready() / Task.then() ??
            //   ?findReturnType7 get/ready ?
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                if (m->member == "get" || m->member == "ready" || m->member == "then"){
                    std::string objType = inferExprType(m->object);

                    // ?Task<...>
                    std::string checkType = objType;
                    auto ltPos = checkType.find('<');
                    std::string baseType = (ltPos != std::string::npos)
                                         ? checkType.substr(0, ltPos) : checkType;
                    auto colonPos = baseType.rfind("::");
                    std::string shortBase = (colonPos != std::string::npos)
                                          ? baseType.substr(colonPos + 2) : baseType;

                    if (shortBase == "Task" && ltPos != std::string::npos && checkType.back() == '>'){
                        std::string inner = checkType.substr(ltPos + 1, checkType.size() - ltPos - 2);
                        // ?T
                        auto innerColon = inner.rfind("::");
                        std::string shortInner = (innerColon != std::string::npos)
                                               ? inner.substr(innerColon + 2) : inner;

                        if (m->member == "get"){
                            return shortInner;   // Task<T>.get() ?T
                        }
                        if (m->member == "ready"){
                            return "bool";       // Task<T>.ready() ?bool
                        }
                        // then() ?void?Vox ?
                        return "void";
                    }
                }
            }

            // ?st / string / Dict ?
            //   ?`Pipe[].indexOf(x)` ?int?"?"?
            //   ?variadic ?
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                const std::string objT = inferExprType(m->object);
                const std::string base = memberBaseType(objT);
                if ((base == "List" || base == "FinalList") &&
                    m->member == "pop") {
                    std::string elem = containerElementTypeOf(objT);
                    if (!elem.empty()) return elem;
                }
                const auto& all = builtinMemberTypes();
                auto typeIt = all.find(base);
                if (typeIt != all.end()){
                    auto memIt = typeIt->second.find(m->member);
                    if (memIt != typeIt->second.end() && !memIt->second.empty()){
                        return memIt->second;
                    }
                }
            }

            // ??receiver ?resolveCallParams / checkCallArgs
            std::string name;
            std::string fallbackName = callCalleeName(n->callee);

            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string cls = inferReceiverClass(m->object);
                if (!cls.empty()){
                    name = cls + "." + m->member;
                }
            }
            if (name.empty()) name = fallbackName;

            if (!name.empty()){
                std::string ret = findReturnType(name);
                if (!ret.empty()){
                    // ??/ U / ...?any
                    if (ret.size() <= 2 && std::isupper((unsigned char)ret[0])){
                        return "any";
                    }
                    return ret;
                }


                // ?eiver ?callCalleeName
                if (name != fallbackName && !fallbackName.empty()){
                    ret = findReturnType(fallbackName);
                    if (!ret.empty()) return ret;
                }
            }

            // 2. st<any>() ?
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)) {
                std::string varType = lookupVarType(v->name);
                if (!varType.empty() && varType != "?") {
                    std::string ret;
                    std::vector<std::string> params;
                    if (splitFunctionType(varType, ret, params)) return ret;
                    std::string clsName = lastTypeSegment(varType);
                    while (!clsName.empty() && clsName.back() == '?') clsName.pop_back();
                    auto cit = _classCallReturns.find(clsName);
                    if (cit != _classCallReturns.end()) return cit->second;
                }
            }

            return "?";
        }

        if (auto n = std::dynamic_pointer_cast<IndexNode>(node)){
            std::string objType = inferExprType(n->object);

            if (isPointTypeName(objType)) return pointElementType(objType);

            if (objType == "string"){
                return "string";
            }

            auto parts = extractTypeArgs(objType);

            if (objType.rfind("Dict<", 0) == 0 ||
                objType.rfind("FinalDict<", 0) == 0){
                if (parts.size() == 2){
                    return parts[1];
                }
                return "?";
            }

            if (objType.rfind("List<", 0) == 0 ||
                objType.rfind("FinalList<", 0) == 0){
                if (parts.size() == 1){
                    return parts[0];
                }
                return "?";
            }

            if (!n->magicIndexReturnType.empty()) return n->magicIndexReturnType;
            if (classHasMagic(objType, "_index_")) {
                auto overloads = collectClassIndexOverloads(magicShortClass(objType));
                std::string actualIndex = inferExprType(n->index);
                const MagicIndexOverload* picked =
                    pickIndexOverload(overloads, 1, actualIndex);
                if (picked) return picked->second;
            }
            return "?";
        }
        if (auto n = std::dynamic_pointer_cast<ListLiteralNode>(node)){
            if (n->items.empty()){
                return n->targetType.empty() ? "List<?>" : n->targetType;
            }

            return "List<" + inferExprType(n->items[0]) + ">";
        }
        if (auto n = std::dynamic_pointer_cast<ListCompNode>(node)){
            if (!n->targetType.empty()) return n->targetType; // ?
            std::string inner = inferExprType(n->expr);
            return "List<" + inner + ">";
        }
        if (std::dynamic_pointer_cast<DictLiteralNode>(node)){
            // ??
            if (auto d = std::dynamic_pointer_cast<DictLiteralNode>(node)){
                if (d->keys.empty()){
                    return d->targetType.empty() ? "Dict<?,?>" : d->targetType;
                }

                std::string keyType = inferExprType(d->keys[0]);
                std::string valueType = inferExprType(d->values[0]);

                return "Dict<" + keyType + ", " + valueType + ">";
            }
            return "Dict<?,?>";
        }
        return "?";
    }

    static bool isFloatType(const std::string& t){
        return t == "float" || t == "double";
    }
    static bool isNumericType(const std::string& t){
        return isIntegerType(t) || isFloatType(t);
    }
    static std::string widerNumeric(const std::string& a, const std::string& b){
        // ?
        if (a == "double" || b == "double") return "double";
        if (a == "float"  || b == "float")  return "float";
        return widerInteger(a, b);
    }

    // _mod_Code_window::Window ?Window
    static std::string lastTypeSegment(const std::string& t){
        auto pos = t.rfind("::");
        if (pos == std::string::npos) return t;
        return t.substr(pos + 2);
    }

    bool isAssignable(const std::string& a, const std::string& e) {
        if (typeCompatible(a, e)) return true;

        // ?11?
        auto matchesNewTarget = [&](const std::string& key) {
            auto it = _classNewTargetType.find(key);
            if (it == _classNewTargetType.end()) return false;
            for (const auto& targetType : it->second) {
                if (typeCompatible(a, targetType)) return true;
            }
            return false;
        };
        if (matchesNewTarget(e)) return true;

        // ?
        std::string shortExp = lastTypeSegment(e);
        if (matchesNewTarget(shortExp)) return true;

        return false;
    }

    // A `ref T` argument binds a C++ reference, so it cannot use the normal
    // value compatibility rules (any -> T, numeric widening, optionals, ...).
    // The underlying variable type must produce the same C++ type as T.
    bool isRefAssignable(const std::string& actual, const std::string& expected) const {
        if (actual.empty() || actual == "?" || expected == "?" ||
            expected.empty()) return true;
        if (actual == expected) return true;
        if (actual == "any" || expected == "any") return false;
        return mapTypeToC(actual) == mapTypeToC(expected);
    }

    // inferExprType(VariableNode) unwraps Reactive<T> to T for value reads.
    // A ref argument binds the actual lvalue instead, so it must keep the
    // declared storage type Reactive<T>.
    std::string refArgumentTargetType(const AstNodePtr& target) {
        if (auto v = std::dynamic_pointer_cast<VariableNode>(target)) {
            std::string t = lookupVarType(v->name);
            if (t.empty() || t == "?") {
                auto pit = _parseVarTypes.find(v->name);
                if (pit != _parseVarTypes.end()) t = pit->second;
            }
            if (!t.empty() && t != "?") return t;
        }
        return inferExprType(target);
    }

    // A shared-owned class cannot use the C++ conversion constructor made
    // from `_new_(T)` directly (the variable type is std::shared_ptr<Class>).
    // Rewrite such single-parameter conversions to an explicit helper call.
    void wrapSharedOwnedNewConversion(AstNodePtr& node,
                                      const std::string& expected,
                                      int line){
        if (!node || expected.empty() || expected.back() == '?') return;
        if (!vox_is_shared_owned(expected)) return;
        std::string actual = inferExprType(node);
        if (typeCompatible(actual, expected)) return;
        if (!isAssignable(actual, expected)) return;
        auto callee = std::make_shared<VariableNode>(
            "vox::vox_adapt_new_value<" + mapTypeToC(expected) + ">");
        node = std::make_shared<CallNode>(
            callee, std::vector<AstNodePtr>{node}, line);
    }

    static std::string magicShortClass(std::string t){
        while (!t.empty() && (t.back() == '?' || t.back() == '&')) t.pop_back();
        if (t.rfind("weak ", 0) == 0) t = t.substr(5);
        auto lt = t.find('<');
        if (lt != std::string::npos) t = t.substr(0, lt);
        t = lastTypeSegment(t);
        auto dot = t.rfind('.');
        if (dot != std::string::npos) t = t.substr(dot + 1);
        return t;
    }

    std::vector<MagicIndexOverload> collectClassIndexOverloads(const std::string& clsName) const {
        std::vector<MagicIndexOverload> out;
        std::set<std::string> seen;
        std::string cur = magicShortClass(clsName);
        for (int depth = 0; depth < 16 && !cur.empty() && seen.insert(cur).second; ++depth) {
            auto it = _classIndexOverloads.find(cur);
            if (it != _classIndexOverloads.end()) {
                out.insert(out.end(), it->second.begin(), it->second.end());
            }
            auto bit = _classBaseMap.find(cur);
            if (bit == _classBaseMap.end()) break;
            cur = magicShortClass(bit->second);
        }
        return out;
    }

    // Pick the best matching _index_ overload. Exact parameter type matches
    // beat assignable conversions (e.g. string key vs bool/char conversion).
    const MagicIndexOverload* pickIndexOverload(
        const std::vector<MagicIndexOverload>& overloads,
        std::size_t arity,
        const std::string& indexType,
        const std::string* valueType = nullptr){
        const MagicIndexOverload* best = nullptr;
        int bestScore = INT_MAX;
        for (const auto& ov : overloads) {
            if (ov.first.size() != arity) continue;
            if (!isAssignable(indexType, ov.first[0].type)) continue;
            int score = (indexType == ov.first[0].type) ? 0 : 1;
            if (arity == 2) {
                if (!valueType || !isAssignable(*valueType, ov.first[1].type)) continue;
                if (*valueType != ov.first[1].type) score += 1;
            }
            if (score < bestScore) {
                best = &ov;
                bestScore = score;
            }
        }
        return best;
    }

    bool typeCompatible(const std::string& actual, const std::string& expected){
        std::string a = unwrapReactive(actual);
        std::string e = unwrapReactive(expected);
        
        if (a == "?" || e == "?") return true;
        if (a == e) return true;
        if (a == "any" || e == "any" || a == "VoxObject" || e == "VoxObject") return true;
        if (a == "null" && isPointTypeName(e)) return true;

        // ?
        // _classBaseMap ?class ?
        {
            std::string actualClass = lastTypeSegment(a);
            std::string expectedClass = lastTypeSegment(e);
            if (isDerivedFrom(actualClass, expectedClass)) return true;
        }

        // ?11?Task<any> ?Task<T> ?
        if (actual.rfind("Task<any>", 0) == 0 && expected.rfind("Task<", 0) == 0) return true;
        if (expected.rfind("Task<any>", 0) == 0 && actual.rfind("Task<", 0) == 0) return true;

        // ?T ?T?
        if (!e.empty() && e.back() == '?' && a != "null") {
            std::string innerExp = e.substr(0, e.size() - 1);
            if (typeCompatible(a, innerExp)) return true;
        }

        // ???
        std::string aRet, eRet;
        std::vector<std::string> aParams, eParams;
        if (splitFunctionType(a, aRet, aParams) &&
            splitFunctionType(e, eRet, eParams)) {
            if (aParams.size() != eParams.size()) return false;
            for (std::size_t i = 0; i < aParams.size(); ++i) {
                if (!typeCompatible(aParams[i], eParams[i])) return false;
            }
            // ?int -> any?
            if (!typeCompatible(aRet, eRet)) return false;
            return true;
        }

        // ?string ?char ?
        if (a == "string" && e == "char") return true;
        if (a == "char" && e == "string") return true;

        // ?List<T> <-> FinalList<T>t<K,V> <-> FinalDict<K,V> ?
        {
            auto parseContainer = [](const std::string& t,
                                     std::string& kind, std::string& inner) -> bool
            {
                if (t.compare(0, 10, "FinalList<") == 0 && t.back() == '>'){
                    kind = "List"; inner = t.substr(10, t.size() - 11); return true;
                }
                if (t.compare(0, 5, "List<") == 0 && t.back() == '>'){
                    kind = "List"; inner = t.substr(5, t.size() - 6); return true;
                }
                if (t.compare(0, 10, "FinalDict<") == 0 && t.back() == '>'){
                    kind = "Dict"; inner = t.substr(10, t.size() - 11); return true;
                }
                if (t.compare(0, 5, "Dict<") == 0 && t.back() == '>'){
                    kind = "Dict"; inner = t.substr(5, t.size() - 6); return true;
                }
                return false;
            };
            std::string aKind, aInner, eKind, eInner;
            bool aIsC = parseContainer(a, aKind, aInner);
            bool eIsC = parseContainer(e, eKind, eInner);
            if (aIsC && eIsC && aKind == eKind){
                auto splitTop = [](const std::string& s){
                    std::vector<std::string> parts;
                    int depth = 0;
                    std::size_t start = 0;
                    for (std::size_t i = 0; i < s.size(); ++i){
                        char c = s[i];
                        if (c == '<') depth++;
                        else if (c == '>') depth--;
                        else if (c == ',' && depth == 0){
                            parts.push_back(s.substr(start, i - start));
                            start = i + 1;
                        }
                    }
                    parts.push_back(s.substr(start));
                    for (auto& p : parts){
                        while (!p.empty() && p.front() == ' ') p.erase(p.begin());
                        while (!p.empty() && p.back()  == ' ') p.pop_back();
                    }
                    return parts;
                };
                auto aParts = splitTop(aInner);
                auto eParts = splitTop(eInner);
                if (aParts.size() == eParts.size()){
                    bool allMatch = true;
                    for (std::size_t i = 0; i < aParts.size(); ++i){
                        if (!typeCompatible(aParts[i], eParts[i])){
                            allMatch = false;
                            break;
                        }
                    }
                    if (allMatch) return true;
                }
            }
        }

        if (lastTypeSegment(a) == lastTypeSegment(e)) return true;
        if (isIntegerType(a) && isIntegerType(e)) return true;
        if (isNumericType(a) && isNumericType(e)) return true;

        // ??_bool_ ??bool ?
        if (e == "bool"){
            std::string cls = lastTypeSegment(a);
            if (_classesWithBoolOp.count(cls)) return true;
        }
        return false;
    }

    bool isSingleTupleSource(int line) const {
        std::string source = getLine(line);
        if (source.empty()) return false;

        std::size_t equalPos = source.find('=');
        if (equalPos == std::string::npos) return false;

        std::size_t begin = equalPos + 1;
        while (begin < source.size() &&
               (source[begin] == ' ' || source[begin] == '\t')){
            ++begin;
        }

        std::size_t end = source.find(';', begin);
        if (end == std::string::npos){
            end = source.size();
        }

        while (end > begin &&
               (source[end - 1] == ' ' ||
                source[end - 1] == '\t')){
            --end;
        }

        if (end <= begin + 1) return false;
        if (source[begin] != '(' || source[end - 1] != ')') return false;

        int depth = 0;
        bool hasTopLevelComma = false;

        for (std::size_t i = begin; i < end; ++i){
            char c = source[i];

            if (c == '('){
                ++depth;
            } else if (c == ')'){
                --depth;
            } else if (c == ',' && depth == 1){
                hasTopLevelComma = true;
            }
        }

        return depth == 0 && !hasTopLevelComma;
    }

    void checkDuplicateDictKeys(const std::shared_ptr<DictLiteralNode>& d){
        if (!d) return;
        std::set<std::string> seen;
        for (std::size_t i = 0; i < d->keys.size(); ++i){
            auto k = d->keys[i];
            if (!k) continue;
            bool literal = std::dynamic_pointer_cast<StringNode>(k) ||
                           std::dynamic_pointer_cast<NumberNode>(k) ||
                           std::dynamic_pointer_cast<BoolNode>(k) ||
                           std::dynamic_pointer_cast<CharNode>(k);
            if (!literal) continue;
            std::string repr = k->toString();
            if (!seen.insert(repr).second){
                int ln = (i < d->keyLines.size() && d->keyLines[i] > 0) ? d->keyLines[i] : 1;
                int cl = (i < d->keyCols.size() && d->keyCols[i] > 0) ? d->keyCols[i] : 1;
                int le = (i < d->keyLens.size() && d->keyLens[i] > 0) ? d->keyLens[i] : 1;
                throwAtPos(EX_VALUE, "duplicate dict key " + repr, ln, cl, le);
            }
        }
    }

    void checkExprAssignable(AstNodePtr& node, const std::string& expected, int line){
        if (!node || expected.empty() || expected == "?" || expected == "any" || expected == "VoxObject"){
            return;
        }
        {
            int64_t literalValue = 0;
            std::string range = integerTypeRangeText(expected);
            if (!range.empty() &&
                integerLiteralValue(node, literalValue) &&
                !integerLiteralFitsType(node, expected)) {
                auto [errorCol, errorLen] = locateAssignmentValue(line);
                throwAtPos(EX_ARGUMENT,
                    "integer literal " + std::to_string(literalValue) +
                    " does not fit in '" + displayTypeName(expected) +
                    "' (valid range " + range + "). Use a wider type such as 'int64' ^^",
                    line, errorCol, errorLen);
            }
        }

        auto args = extractTypeArgs(expected);

        if (expected.rfind("tuple<", 0) == 0 || expected.rfind("tuple[", 0) == 0 || expected.rfind("std::tuple<", 0) == 0) {
            std::string actual = inferExprType(node);
            auto tupleArgs = extractTypeArgs(expected);
            bool singleTupleOk = tupleArgs.size() == 1 && isSingleTupleSource(line) &&
                                 typeCompatible(actual, tupleArgs[0]);
            if (!singleTupleOk && actual != "?" && actual != "any" &&
                actual.rfind("tuple<", 0) != 0 && actual.rfind("std::tuple<", 0) != 0) {
                std::string srcLine = getLine(line);
                std::size_t eq = srcLine.rfind('=');
                int tcol = 0, tlen = 1;
                if (eq != std::string::npos) {
                    std::size_t start = eq + 1;
                    while (start < srcLine.size() && (srcLine[start] == ' ' || srcLine[start] == '\t')) ++start;
                    std::size_t end = srcLine.size();
                    while (end > start && (srcLine[end - 1] == ' ' || srcLine[end - 1] == '\t' ||
                                           srcLine[end - 1] == ')' || srcLine[end - 1] == ';')) --end;
                    tcol = (int)start; tlen = (int)(end - start);
                }
                throwTypeMismatch(actual, expected, line, tcol, tlen);
            }
        }

        if (auto dict = std::dynamic_pointer_cast<DictLiteralNode>(node)){
            checkDuplicateDictKeys(dict);
            if ((expected.rfind("Dict<", 0) == 0 || expected.rfind("FinalDict<", 0) == 0) && args.size() == 2){
                for (auto& item : dict->keys){
                    checkExprAssignable(item, args[0], line);
                }

                for (auto& item : dict->values){
                    checkExprAssignable(item, args[1], line);
                }

                return;
            }

            if (dict->keys.empty()){
                return;
            }
        }

        if (auto list = std::dynamic_pointer_cast<ListLiteralNode>(node)){
            if ((expected.rfind("List<", 0) == 0 || expected.rfind("FinalList<", 0) == 0) && args.size() == 1){
                for (auto& item : list->items){
                    checkExprAssignable(item, args[0], line);
                }

                return;
            }

            if (list->items.empty()){
                return;
            }
        }

        std::string actual = inferExprType(node);

        if (isAssignable(actual, expected)){
            // ??shared_ptr  ui = new Button(...) / ?
            std::string shortExp = lastTypeSegment(expected);
            std::string shortAct = lastTypeSegment(actual);
            if (vox_is_shared_owned(shortExp) && !vox_is_shared_owned(shortAct) &&
                (_knownClasses.count(shortAct) || _classToNamespace.count(shortAct))) {
                std::string fullAct = shortAct;
                auto nsIt = _classToNamespace.find(shortAct);
                if (nsIt != _classToNamespace.end()) {
                    for (const auto& ns : nsIt->second) {
                        if (!ns.empty()) { fullAct = ns + "::" + shortAct; break; }
                    }
                }
                auto boxCall = std::make_shared<CallNode>(
                    std::make_shared<VariableNode>("std::make_shared<" + fullAct + ">"),
                    std::vector<AstNodePtr>{ node }, line);
                node = boxCall;
            }
            return;
        }

        auto expectedArgs = extractTypeArgs(expected);

        if (expected.rfind("tuple<", 0) == 0 &&
            expected.back() == '>' &&
            expectedArgs.size() == 1 &&
            isSingleTupleSource(line) &&
            typeCompatible(actual, expectedArgs[0])){

            return;
        }

        // st<int> x = obj;?_list_/_dict_/...?
        {
            std::string shortAct = lastTypeSegment(actual);
            auto adot = shortAct.rfind('.');
            if (adot != std::string::npos) shortAct = shortAct.substr(adot + 1);
            auto clsIt = _classMembers.find(shortAct);
            if (clsIt != _classMembers.end()) {
                std::string magic;
                if (expected.rfind("List<", 0) == 0)            magic = "_list_";
                else if (expected.rfind("FinalList<", 0) == 0)   magic = "_finalList_";
                else if (expected.rfind("Dict<", 0) == 0)        magic = "_dict_";
                else if (expected.rfind("FinalDict<", 0) == 0)   magic = "_finalDict_";
                if (!magic.empty() && clsIt->second.count(magic) > 0) {
                    node = std::make_shared<CastNode>(expected, node, nullptr, line);
                    return;
                }
            }
        }

        auto [errorCol, errorLen] = locateAssignmentValue(line);

        if (errorCol == 0 && errorLen == 1){
            std::string source = getLine(line);

            std::string needle;
            if (actual.rfind("List<", 0) == 0){
                needle = "command[3:]";
            }

            if (!needle.empty()){
                std::size_t pos = source.find(needle);
                if (pos != std::string::npos){
                    errorCol = static_cast<int>(pos);
                    errorLen = static_cast<int>(needle.size());
                }
            }
        }

        throwTypeMismatch(actual, expected, line, errorCol, errorLen);
    }


    // ??"vox_mod_Code_async::Task<int64>" ?["int64"]
    //   ?"Dict<string, List<int>>" ?["string", "List<int>"]
    static std::vector<std::string> extractTypeArgs(const std::string& typeName){
        auto lt = typeName.find('<');
        if (lt == std::string::npos) return {};
        if (typeName.empty() || typeName.back() != '>') return {};

        std::string inner = typeName.substr(lt + 1, typeName.size() - lt - 2);
        std::vector<std::string> result;

        auto trim = [](std::string s){
            while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
                s.erase(s.begin());
            while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
                s.pop_back();
            return s;
        };

        int depth = 0;
        std::size_t start = 0;
        for (std::size_t i = 0; i < inner.size(); ++i){
            char c = inner[i];
            if (c == '<') depth++;
            else if (c == '>') depth--;
            else if (c == ',' && depth == 0){
                result.push_back(trim(inner.substr(start, i - start)));
                start = i + 1;
            }
        }
        std::string last = trim(inner.substr(start));
        if (!last.empty()) result.push_back(last);

        // ??
        std::vector<std::string> filtered;
        for (auto& s : result){
            if (!s.empty()) filtered.push_back(std::move(s));
        }
        return filtered;
    }


    // ---------- Point<T> helpers ----------
    // Point is the class from Code/point, not a global built-in.  A qualified
    // `vox_mod_Code_point::Point<...>` (produced by normal import resolution) is
    // always Point; a bare `Point<...>` is only accepted when the module was
    // actually imported into the current scope.
    bool isPointUnqualifiedImported() const {
        auto it = _fromImportedNames.find("Point");
        if (it != _fromImportedNames.end() && it->second.count("vox_mod_Code_point") > 0) return true;
        return _importAllNs.count("vox_mod_Code_point") > 0;
    }
    bool isPointModuleImported() const {
        if (_moduleKey == "vox_mod_Code_point") return true;
        return _importedModules.count("vox_mod_Code_point") > 0
            || isPointUnqualifiedImported();
    }
    bool isPointTypeName(const std::string& raw) const {
        std::string t = raw;
        while (!t.empty() && (t.back() == '?' || t.back() == '&')) t.pop_back();
        auto lt = t.find('<');
        if (lt == std::string::npos) return false;
        std::string base = t.substr(0, lt);
        while (!base.empty() && (base.front() == ' ' || base.front() == '\t')) base.erase(base.begin());
        while (!base.empty() && (base.back() == ' ' || base.back() == '\t')) base.pop_back();
        if (base == "vox_mod_Code_point::Point") return true;
        return base == "Point" && isPointUnqualifiedImported();
    }
    static std::string pointElementType(const std::string& raw){
        auto args = extractTypeArgs(raw);
        return args.size() == 1 ? args[0] : std::string();
    }

    // ??ListLiteralNode ?
    void propagateListLiteralType(const AstNodePtr& node, const std::string& typeName) {
        if (!node || typeName.empty()) return;   // ?typeName == "any"

        if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(node)) {
            ll->targetType = typeName;
            if (typeName == "any") return;

            auto typeArgs = extractTypeArgs(typeName);
            if (!typeArgs.empty() && typeArgs.size() == 1) {
                for (auto& item : ll->items) {
                    propagateListLiteralType(item, typeArgs[0]);
                }
            }
        } else if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(node)) {
            dl->targetType = typeName;
            if (typeName == "any") return;

            auto typeArgs = extractTypeArgs(typeName);
            if (typeArgs.size() == 2) {
                for (std::size_t i = 0; i < dl->keys.size(); ++i) {
                    propagateListLiteralType(dl->keys[i], typeArgs[0]);
                    propagateListLiteralType(dl->values[i], typeArgs[1]);
                }
            }
        } else if (auto tn = std::dynamic_pointer_cast<TupleNode>(node)) {
            // ??tuple<int?, int?> ?
            if (typeName.rfind("tuple<", 0) == 0 && typeName.back() == '>') {
                auto parts = extractTypeArgs(typeName);
                for (std::size_t i = 0; i < tn->items.size() && i < parts.size(); ++i) {
                    propagateListLiteralType(tn->items[i], parts[i]);
                    propagateNullType(tn->items[i], parts[i]); // ?null ?std::nullopt
                }
            }
        }
    }

    // ??AST ?
    std::string inferReceiverClass(const AstNodePtr& obj) const {
        if (!obj) return "";

        // new Cls(...) ?Cls
        if (auto nn = std::dynamic_pointer_cast<NewNode>(obj)){
            std::string cls = nn->className;
            auto nsPos = cls.rfind("::");
            if (nsPos != std::string::npos) cls = cls.substr(nsPos + 2);
            auto ltPos = cls.find('<');
            if (ltPos != std::string::npos) cls = cls.substr(0, ltPos);
            return cls;
        }

        // ???
        if (auto v = std::dynamic_pointer_cast<VariableNode>(obj)){
            // ??
            std::string nm = v->name;
            static const std::string voxPrefix = "vox_g_";
            if (nm.size() > voxPrefix.size() &&
                nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                nm = nm.substr(voxPrefix.size());
            }

            if (_knownClasses.count(nm) > 0)      return nm;
            if (_knownInterfaces.count(nm) > 0)   return nm;

            std::string t = lookupVarType(nm);
            if (t.empty() || t == "?") return "";

            auto ltPos = t.find('<');
            if (ltPos != std::string::npos) t = t.substr(0, ltPos);
            
            // ????Window??
            auto qPos = t.find('?');
            if (qPos != std::string::npos) t = t.substr(0, qPos);

            auto nsPos = t.rfind("::");
            if (nsPos != std::string::npos) t = t.substr(nsPos + 2);
            
            if (lookupVarType(nm) == "?"){
                return nm;
            }
            return t;
        }

        // self ??
        if (auto sn = std::dynamic_pointer_cast<SelfNode>(obj)){
            return sn->isAppendSelf ? _currentAppendHostClass : _currentClassName;
        }

        if (std::dynamic_pointer_cast<OtherNode>(obj)){
            return _currentAppendHostClass;
        }

        // super ??
        if (auto sn = std::dynamic_pointer_cast<SuperNode>(obj)){
            return lastTypeSegment(sn->superClass);
        }

        // ?namespace.var ?11ndow.draw / code.canvas?
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
            if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)){
                // ?
                if (_knownNamespaces.count(v->name) > 0){
                    auto nsIt = _namespaceVars.find(v->name);
                    if (nsIt != _namespaceVars.end()){
                        auto vIt = nsIt->second.find(m->member);
                        if (vIt != nsIt->second.end()){
                            std::string t = vIt->second;
                            // ?
                            auto ltPos = t.find('<');
                            if (ltPos != std::string::npos) t = t.substr(0, ltPos);
                            // ?namespace
                            auto nsPos = t.rfind("::");
                            if (nsPos != std::string::npos) t = t.substr(nsPos + 2);
                            return t;
                        }
                    }
                }
            }
        }

        // ?MemberAccessdow.draw / a.b.c??
        return "";
    }

    static std::string callCalleeName(const AstNodePtr& callee){
        if (auto v = std::dynamic_pointer_cast<VariableNode>(callee)){
            return v->name;
        }
        // ?new Cls(...) ?"Cls"
        if (auto nn = std::dynamic_pointer_cast<NewNode>(callee)){
            std::string cls = nn->className;
            // ?namespace ?"vox_mod_Code_re::Regex" ?"Regex"
            auto nsPos = cls.rfind("::");
            if (nsPos != std::string::npos) cls = cls.substr(nsPos + 2);
            // ?"Regex<int>" ?"Regex"
            auto ltPos = cls.find('<');
            if (ltPos != std::string::npos) cls = cls.substr(0, ltPos);
            return cls;
        }
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(callee)){
            // ??object
            std::string obj = callCalleeName(m->object);
            if (obj.empty()) return m->member;

            // ?
            auto nsPos = obj.rfind("::");
            if (nsPos != std::string::npos) obj = obj.substr(nsPos + 2);

            // ??"a.b." ?
            auto dotPos = obj.rfind('.');
            if (dotPos != std::string::npos){
                obj = obj.substr(dotPos + 1);
            }

            return obj + "." + m->member;
        }
        return "";
    }

    // ??_parseVarTypes
    //   ?/ ?parse 0411?_parseVarTypes ?
    std::string voxInferType(const AstNodePtr& e) {
        if (!e) return "";
        std::string t = inferExprType(e);
        if (t.empty() || t == "?") {
            if (auto v = std::dynamic_pointer_cast<VariableNode>(e)) {
                auto it = _parseVarTypes.find(v->name);
                if (it != _parseVarTypes.end()) t = it->second;
            }
        }
        return t;
    }
    
    // ============================================================
    // ?optional ?+ ???OptUnwrapNode
    //   ???T ?T? ?C++ ?
    // ============================================================
    AstNodePtr voxWrapOpt(AstNodePtr e, const std::string& dstType) {
        if (!e) return e;
        if (dstType.empty()) return e;
        if (dstType == "?" || dstType == "any") return e;   // ?
        if (dstType.back() == '?') return e;                // ?

        // ref ?vox_opt_get_ref ?
        if (std::dynamic_pointer_cast<RefArgNode>(e)) return e;
        // ?
        if (std::dynamic_pointer_cast<OptUnwrapNode>(e)) return e;

        std::string src = voxInferType(e);
        if (src.empty() || src == "?" || src.back() != '?') return e;

        return std::make_shared<OptUnwrapNode>(e);
    }

    void checkCallArgs(CallNode& call){
		std::string name;

		// ??/ ?C++ ??g++ ?
		for (const auto& a : call.args){
			auto v = std::dynamic_pointer_cast<VariableNode>(a);
			if (!v) continue;
			std::string nm = v->name;
			auto p = nm.rfind("::");
			if (p != std::string::npos) nm = nm.substr(p + 2);
			bool isType = _knownClasses.count(nm) > 0 ||
						  _knownInterfaces.count(nm) > 0 ||
						  _knownEnums.count(nm) > 0 ||
						  _knownExceptions.count(nm) > 0;
			bool isNs = _knownNamespaces.count(nm) > 0 || _namespaceAliases.count(nm) > 0;
			if (!isType && !isNs) continue;
			if (_parseVarTypes.count(nm) > 0 || _globalVarNames.count(nm) > 0) continue;
			if (_functionSignatures.count(nm) > 0 || _voxFunctionNames.count(nm) > 0) continue;
			std::string vt = lookupVarType(nm);
			if (!vt.empty() && vt != "?") continue;
			throwAtLine(EX_NAME,
				(isType ? "'" + nm + "' is a type, not a value"
						: "'" + nm + "' is a module, not a value"),
				call.line);
		}

		// ??/ ?/ ?
		//   `ref SomeType`f f()` ?Vox  g++?
		for (const auto& a : call.args){
			auto refNode = std::dynamic_pointer_cast<RefArgNode>(a);
			if (!refNode) continue;
			AstNodePtr tgt = refNode->target;
			bool isLValue =
				   std::dynamic_pointer_cast<VariableNode>(tgt) != nullptr
				|| std::dynamic_pointer_cast<MemberAccessNode>(tgt) != nullptr
				|| std::dynamic_pointer_cast<IndexNode>(tgt) != nullptr;
			if (!isLValue){
				throwAtLine(EX_ARGUMENT,
					"'ref' argument must be a variable, field or element (something writable), "
					"not an expression",
					call.line);
			}
			if (auto v = std::dynamic_pointer_cast<VariableNode>(tgt)){
				std::string nm = v->name;
				auto p = nm.rfind("::");
				if (p != std::string::npos) nm = nm.substr(p + 2);
				static const std::string vp = "vox_g_";
				if (nm.size() > vp.size() && nm.compare(0, vp.size(), vp) == 0){
					nm = nm.substr(vp.size());
				}
				std::string vt = lookupVarType(nm);
				if (!vt.empty() && vt != "?") continue;   // ?
				if (_parseVarTypes.count(nm) > 0 || _globalVarNames.count(nm) > 0) continue;
				bool isType = _knownClasses.count(nm) > 0 ||
							  _knownInterfaces.count(nm) > 0 ||
							  _knownEnums.count(nm) > 0 ||
							  _knownExceptions.count(nm) > 0;
				bool isModule = _knownNamespaces.count(nm) > 0 || _namespaceAliases.count(nm) > 0;
				bool isFunc = _functionSignatures.count(nm) > 0 || _voxFunctionNames.count(nm) > 0;
				if (isType || isModule || isFunc){
					throwAtLine(EX_ARGUMENT,
						"'ref " + nm + "' is not a variable -'ref' needs a variable, field or "
						"element to write back to",
						call.line);
				}
			}
		}

		auto displayCallName = [&](std::string raw) -> std::string {
			for (std::size_t i = 0; i + 1 < raw.size(); ++i){
				if (raw[i] == '.' && raw[i + 1] != '.'){
					raw[i] = ':';
					raw.insert(i + 1, ":");
					++i;
				}
			}
			return displayTypeName(raw);
		};

        auto displayDiagnosticType = [&](std::string raw) -> std::string {
			if (raw.find("::") == std::string::npos &&
				raw.rfind("vox_mod_", 0) == 0){
				auto dot = raw.rfind('.');
				if (dot != std::string::npos){
					raw.replace(dot, 1, "::");
				}
			}
			return displayTypeName(raw);
		};

        auto argumentSpan = [&](std::size_t targetIndex) -> std::pair<int, int> {
			std::string src = getLine(call.line);
			if (src.empty()) return {0, 1};

			// CallNode::col ?
			// random.Random( ... )
			int openCol = call.col;
			if (openCol < 0 ||
				openCol >= (int)src.size() ||
				src[openCol] != '('){
				openCol = (int)src.find('(');
			}
			if (openCol < 0 || openCol >= (int)src.size()){
				return {0, 1};
			}

			int argStart = openCol + 1;
			std::size_t currentIndex = 0;
			int parenDepth = 0;
			int bracketDepth = 0;
			int braceDepth = 0;
			bool inString = false;
			bool escaped = false;

			for (int p = openCol + 1; p <= (int)src.size(); ++p){
				char c = (p < (int)src.size()) ? src[p] : '\0';

				if (inString){
					if (escaped){
						escaped = false;
					} else if (c == '\\'){
						escaped = true;
					} else if (c == '"'){
						inString = false;
					}
					continue;
				}

				if (c == '"'){
					inString = true;
					continue;
				}

				bool atTopLevel =
					parenDepth == 0 &&
					bracketDepth == 0 &&
					braceDepth == 0;

				if (atTopLevel && (c == ',' || c == ')' || c == '\0')){
					if (currentIndex == targetIndex){
						int begin = argStart;
						int end = p;

						while (begin < end &&
						       (src[begin] == ' ' || src[begin] == '\t')){
							begin++;
						}
						while (end > begin &&
						       (src[end - 1] == ' ' || src[end - 1] == '\t')){
							end--;
						}

						if (end > begin){
							return {begin, end - begin};
						}
						return {begin, 1};
					}

					if (c == ')'){
						break;
					}

					currentIndex++;
					argStart = p + 1;
					continue;
				}

				if (c == '(') parenDepth++;
				else if (c == ')'){
					if (parenDepth > 0) parenDepth--;
				}
				else if (c == '[') bracketDepth++;
				else if (c == ']'){
					if (bracketDepth > 0) bracketDepth--;
				}
				else if (c == '{') braceDepth++;
				else if (c == '}'){
					if (braceDepth > 0) braceDepth--;
				}
			}

			return {0, 1};
		};

        // ??receiver ?checkCallArgCount ?
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            AstNodePtr obj = m->object;
            while (auto mm = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
                obj = mm->object;
            }
            if (std::dynamic_pointer_cast<SelfNode>(obj)){
                return;
            }
            std::string cls = inferReceiverClass(m->object);
            if (cls.empty()){
                // ??receiver ?calleeName
                name = callCalleeName(call.callee);
                if (name.empty()) return;
            } else {
                name = cls + "." + m->member;
            }
        } else {
            name = callCalleeName(call.callee);
            if (name.empty()) return;
        }

        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(name);
        if (!sigsPtr){
            // ??ref ??
            for (const auto& a : call.args){
                if (std::dynamic_pointer_cast<RefArgNode>(a)){
                    int nameCol = call.col;
                    int nameLen = static_cast<int>(name.size());

                    if (nameCol >= nameLen) {
                        nameCol -= nameLen;
                    } else {
                        nameCol = inferCol(call.line, name);
                    }

                    std::string displayName = name;
                    for (std::size_t dp = displayName.find("vox_g_"); dp != std::string::npos; dp = displayName.find("vox_g_", dp)) {
                        displayName.erase(dp, 6);
                    }
                    warn(call.line,
                         "cannot verify 'ref' consistency for '" + displayName +
                         "' -- function signature unknown",
                         nameCol,
                         nameLen);
                    break;
                }
            }
            return;
        }

        const auto& allSigs = *sigsPtr;
        if (allSigs.empty()) return;

        // 1) ?
        std::vector<const std::vector<Param>*> candidates;
        for (const auto& sig : allSigs){
            if (sig.size() == call.args.size()){
                candidates.push_back(&sig);
            }
        }
        // ?variadic ?
        if (candidates.empty()){
            for (const auto& sig : allSigs){
                for (const auto& p : sig){
                    if (p.isVariadic){ candidates.push_back(&sig); break; }
                }
            }
        }
        if (candidates.empty()) return;

        // ?ref 
        //   ?ref ?
        //   ?
        {
            // ?ref ?button) ?ref ?UI ?
            // add(ref button) ?ref ?ref ?
            {
                std::vector<const std::vector<Param>*> shapeOk;
                for (auto* cand : candidates) {
                    bool ok = true;
                    std::size_t n = std::min(call.args.size(), cand->size());
                    for (std::size_t i = 0; i < n; ++i) {
                        bool declRef = (*cand)[i].isRef;
                        bool argRef = std::dynamic_pointer_cast<RefArgNode>(call.args[i]) != nullptr
                                    && !isPointTypeName((*cand)[i].type);
                        if (declRef != argRef) { ok = false; break; }
                    }
                    if (ok) shapeOk.push_back(cand);
                }
                if (!shapeOk.empty()) candidates.swap(shapeOk);
            }

            const std::vector<Param>& firstParams = *candidates[0];
            std::size_t nRefCheck = std::min(call.args.size(), firstParams.size());

            // 1}111S
            std::string shortName = displayCallName(name);

            for (std::size_t i = 0; i < nRefCheck; ++i){
                bool declRef = firstParams[i].isRef;
                bool argRef  = std::dynamic_pointer_cast<RefArgNode>(call.args[i]) != nullptr
                             && !isPointTypeName(firstParams[i].type);

                if (declRef && !argRef){
                    throwAtLine(EX_ARGUMENT,
                        "'" + shortName + "' argument " + std::to_string(i + 1)
                        + " ('" + firstParams[i].name + "') must be passed as 'ref "
                        + firstParams[i].name + "'",
                        call.line);
                }
                if (!declRef && argRef){
                    throwAtLine(EX_ARGUMENT,
                        "'" + shortName + "' argument " + std::to_string(i + 1)
                        + " is not a ref parameter; remove 'ref' from the call",
                        call.line);
                }
            }
        }

        // 2) ?ref 
        bool anyMatch = false;
        const std::vector<Param>* matchedParams = nullptr;
        for (auto* cand : candidates){
            // ?variadic ?
            std::size_t varIdx = cand->size();
            for (std::size_t i = 0; i < cand->size(); ++i){
                if ((*cand)[i].isVariadic){ varIdx = i; break; }
            }

            bool sigOk = true;

            // ref + 1?
            std::size_t nFixed = std::min(call.args.size(), varIdx);
            for (std::size_t i = 0; i < nFixed; ++i){
                bool declRef = (*cand)[i].isRef;
                bool argRef = std::dynamic_pointer_cast<RefArgNode>(call.args[i]) != nullptr
                            && !isPointTypeName((*cand)[i].type);

                if (declRef != argRef){
                    sigOk = false;
                    break;
                }

                std::string actual = inferExprType(call.args[i]);
                std::string expected = (*cand)[i].type;

                bool compatible = isAssignable(actual, expected);
                if (compatible && !declRef &&
                    !integerLiteralFitsType(call.args[i], expected)) {
                    compatible = false;
                }
                if (declRef) {
                    if (auto ra = std::dynamic_pointer_cast<RefArgNode>(call.args[i])) {
                        actual = refArgumentTargetType(ra->target);
                    }
                    compatible = isRefAssignable(actual, expected);
                    // `any` -> T value conversion is allowed for a ref argument:
                    // codegen uses a T temporary and writes the final T back into
                    // the Any after the call.
                    if (!compatible && actual == "any" && expected != "any" &&
                        !expected.empty() && expected != "?") {
                        compatible = true;
                    }
                }
                if (!compatible){
                    sigOk = false;
                    break;
                }
            }

            // ?variadic ?
            //   ?anyMatch=true?`remove(int)` ?
            //    ?C++?
            if (sigOk && varIdx < cand->size()){
                const Param& vp = (*cand)[varIdx];
                // *string ?vox_str(...) ?any ?
                if (vp.type != "any" && vp.type != "string"){
                    for (std::size_t i = varIdx; i < call.args.size(); ++i){
                        std::string actual = inferExprType(call.args[i]);
                        if (isAssignable(actual, vp.type)) {
                            if (integerLiteralFitsType(call.args[i], vp.type)) continue;
                            sigOk = false;
                            break;
                        }

                        // ?List ?variadic
                        if (cand->size() == 1 && varIdx == 0 && call.args.size() == 1 &&
                            std::dynamic_pointer_cast<ListLiteralNode>(call.args[i])){
                            continue;
                        }

                        sigOk = false;
                        break;
                    }
                }
            }

            if (sigOk){
                // A `ref lvalue` argument for a Point<T> parameter is an address expression, not a ref parameter.
                std::size_t nPointArgs = std::min(call.args.size(), cand->size());
                for (std::size_t i = 0; i < nPointArgs; ++i) {
                    if (!isPointTypeName((*cand)[i].type)) continue;
                    if (auto r = std::dynamic_pointer_cast<RefArgNode>(call.args[i])) {
                        r->isCallArgument = false;
                    }
                }
                anyMatch = true;
                matchedParams = cand;
                break;
            }
        }
        if (anyMatch) {
            if (matchedParams) {
                call.anyRefConvertTypes.assign(call.args.size(), "");
                for (std::size_t i = 0; i < call.args.size(); ++i) {
                    if (i >= matchedParams->size()) break;
                    const Param& p = (*matchedParams)[i];
                    if (p.isRef) {
                        if (auto ra = std::dynamic_pointer_cast<RefArgNode>(call.args[i])) {
                            std::string actual = refArgumentTargetType(ra->target);
                            if (actual == "any" && p.type != "any" &&
                                !p.type.empty() && p.type != "?") {
                                call.anyRefConvertTypes[i] = p.type;
                            }
                        }
                        continue;
                    }
                    if (p.isVariadic) continue;
                    wrapSharedOwnedNewConversion(call.args[i], p.type, call.line);
                }
            }
            return;
        }

        // 3) ?
        const std::vector<Param>& params = *candidates[0];
        std::size_t n = std::min(call.args.size(), params.size());

        std::string shortName = displayCallName(name);

        // ?ref ?
        for (std::size_t i = 0; i < n; ++i){
            bool declRef = params[i].isRef;
            bool argRef  = std::dynamic_pointer_cast<RefArgNode>(call.args[i]) != nullptr
                         && !isPointTypeName(params[i].type);
            if (declRef && !argRef){
                throwAtLine(EX_ARGUMENT,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " ('" + params[i].name + "') must be passed as 'ref "
                    + params[i].name + "'", call.line);
            }
            if (!declRef && argRef){
                throwAtLine(EX_ARGUMENT,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " is not a ref parameter; remove 'ref' from the call",
                    call.line);
            }
        }

        // 1?
        for (std::size_t i = 0; i < n; ++i){
            std::string actual   = inferExprType(call.args[i]);
            std::string expected = params[i].type;
            bool compatible = isAssignable(actual, expected);
            if (!params[i].isRef && compatible) {
                int64_t literalValue = 0;
                std::string range = integerTypeRangeText(expected);
                if (!range.empty() &&
                    integerLiteralValue(call.args[i], literalValue) &&
                    !integerLiteralFitsType(call.args[i], expected)) {
                    auto [argCol, argLen] = argumentSpan(i);
                    throwAtPos(EX_ARGUMENT,
                        "integer literal " + std::to_string(literalValue) +
                        " does not fit in '" + displayDiagnosticType(expected) +
                        "' for argument " + std::to_string(i + 1) + " ('" +
                        params[i].name + "') of '" + shortName +
                        "' (valid range " + range + "). Use a wider type such as 'int64' ^^",
                        call.line, argCol, argLen);
                }
            }
            if (params[i].isRef){
                if (auto ra = std::dynamic_pointer_cast<RefArgNode>(call.args[i])) {
                    actual = refArgumentTargetType(ra->target);
                }
                compatible = isRefAssignable(actual, expected);
            }
            if (!compatible){
                // ??vox_mod_ ?
                //   actual ?`::`?`.`
                //   ?displayTypeName ?
                std::string showActual   = displayDiagnosticType(actual);
                std::string showExpected = displayDiagnosticType(expected);

                // ??optional ??optional ?hint
                std::string hint;
                if (!actual.empty() && actual.back() == '?' &&
                    expected == actual.substr(0, actual.size() - 1)){
                    hint = "\n  (hint: '" + params[i].name + "' is '" + showActual +
                           "' which may be null.\n"
                           "   Check it first with `if (" + params[i].name + " != null)`, "
                           "or pass a default via `" + params[i].name + " ?? fallback`,\n"
                           "   or relax the signature of '" + shortName + "' to accept '" +
                           showActual + "')";
                }

                auto [argCol, argLen] = argumentSpan(i);

                throwAtPos(EX_TYPE,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " ('" + params[i].name + "') must be '"
                    + showExpected + "', not '" + showActual + "'" + hint,
                    call.line,
                    argCol,
                    argLen);
            }
        }

        // ??variadic ?
        for (auto* cand : candidates){
            std::size_t varIdx = cand->size();
            for (std::size_t i = 0; i < cand->size(); ++i){
                if ((*cand)[i].isVariadic){ varIdx = i; break; }
            }
            if (varIdx >= cand->size()) continue;

            const Param& vp = (*cand)[varIdx];
            if (vp.type == "any" || vp.type == "string") break;

            for (std::size_t i = varIdx; i < call.args.size(); ++i){
                std::string actual = inferExprType(call.args[i]);
                if (isAssignable(actual, vp.type)) continue;
                if (cand->size() == 1 && varIdx == 0 && call.args.size() == 1 &&
                    std::dynamic_pointer_cast<ListLiteralNode>(call.args[i])){
                    continue;
                }

                auto [argCol, argLen] = argumentSpan(i);
                throwAtPos(EX_TYPE,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " ('" + vp.name + "') must be '" + displayDiagnosticType(vp.type)
                    + "', not '" + displayDiagnosticType(actual) + "'",
                    call.line,
                    argCol,
                    argLen);
            }
            break;
        }
    }

    // ----  ----
    void checkConstantIndexOutOfRange(IndexNode& n){
        if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(n.object)){
            if (auto num = std::dynamic_pointer_cast<NumberNode>(n.index)){
                int64_t len = (int64_t)ll->items.size();
                int64_t idx = num->value;
                // ??-len ?len-1
                if (idx < -len || idx >= len) {
                    std::string msg = "index " + std::to_string(idx)
                                    + " out of range for list of size "
                                    + std::to_string(len);
                    // ??IndexNode.col?[' ?
                    throw CompileError(EX_INDEX_OUT, msg,
                        _fileName, getLine(n.line), n.line, n.col,
                        1, msg);
                }
            }
        }
    }

    // ??/ ??""
    // ??static?_parseVarTypes?
    std::string voxStaticElemType(const std::vector<AstNodePtr>& xs){
        if (xs.empty()) return "";
        std::string t;
        for (const auto& x : xs){
            if (!x) return "";
            std::string cur;
            if      (std::dynamic_pointer_cast<NumberNode>(x))  cur = "int";
            else if (std::dynamic_pointer_cast<FloatNode>(x))   cur = "double";
            else if (std::dynamic_pointer_cast<BoolNode>(x))    cur = "bool";
            else if (std::dynamic_pointer_cast<CharNode>(x))    cur = "char";
            else if (std::dynamic_pointer_cast<StringNode>(x))  cur = "string";
            else if (auto nw = std::dynamic_pointer_cast<NewNode>(x)) cur = nw->className;
            else if (auto v  = std::dynamic_pointer_cast<VariableNode>(x)){
                auto it = _parseVarTypes.find(v->name);
                if (it == _parseVarTypes.end()) return "";
                cur = it->second;
            }
            else return "";

            if (cur.empty() || cur == "?") return "";
            if (t.empty()) t = cur;
            else if (t != cur) return "";
        }
        return t;
    }

    // ??`is T`?
    bool isKnownIsTargetNameRec(const std::string& raw) const {
        // ??trim ?parseTypeName ?"Dict<string, int>"?
        auto trim = [](std::string s){
            while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
            while (!s.empty() && (s.back()  == ' ' || s.back()  == '\t')) s.pop_back();
            return s;
        };

        std::string t = trim(raw);

        while (!t.empty() && t.back() == '?') t.pop_back();
        while (t.size() >= 2 && t.compare(t.size() - 2, 2, "[]") == 0){
            t.erase(t.size() - 2);
        }

        auto lt = t.find('<');
        if (lt != std::string::npos){
            std::string base = trim(t.substr(0, lt));
            auto p = base.rfind("::");
            if (p != std::string::npos) base = base.substr(p + 2);

            static const std::set<std::string> kGenericBase = {
                "List", "FinalList", "Dict", "FinalDict",
                "Tuple", "tuple", "Set", "Reactive", "Task"
            };
            if (base == "Point") {
                if (!isPointTypeName(t)) return false;
            } else if (!kGenericBase.count(base)) return false;

            std::string inner = t.substr(lt + 1);
            if (!inner.empty() && inner.back() == '>') inner.pop_back();
            if (trim(inner).empty()) return true;

            int depth = 0;
            std::size_t start = 0;
            for (std::size_t i = 0; i < inner.size(); ++i){
                char c = inner[i];
                if (c == '<')      depth++;
                else if (c == '>') depth--;
                else if (c == ',' && depth == 0){
                    if (!isKnownIsTargetNameRec(inner.substr(start, i - start))) return false;
                    start = i + 1;
                }
            }
            return isKnownIsTargetNameRec(inner.substr(start));
        }

        static const std::set<std::string> kScalars = {
            "int", "string", "bool", "char", "float", "double",
            "void", "any", "byte",
            "int8", "int16", "int32", "int64",
            "uint8", "uint16", "uint32", "uint64"
        };
        static const std::set<std::string> kBare = {
            "List", "FinalList", "Dict", "FinalDict",
            "Tuple", "tuple", "Set", "Reactive", "Task", "VoxObject"
        };

        std::string s = t;
        auto p = s.rfind("::");
        if (p != std::string::npos) s = s.substr(p + 2);

        if (kScalars.count(t) || kScalars.count(s)) return true;
        if (kBare.count(t)    || kBare.count(s))    return true;

        if (_knownClasses.count(t)    || _knownClasses.count(s))    return true;
        if (_knownInterfaces.count(t) || _knownInterfaces.count(s)) return true;
        if (_knownEnums.count(t)      || _knownEnums.count(s))      return true;
        if (_knownExceptions.count(t) || _knownExceptions.count(s)) return true;
        if (_templateParams.count(t)  || _templateParams.count(s))  return true;

        return false;
    }

    void checkIsTargetType(IsNode& n){
        if (isKnownIsTargetNameRec(n.targetType)) return;

        std::string msg = "unknown type '" + displayTypeName(n.targetType)
                        + "' in 'is'";
        throw CompileError(EX_NAME, msg,
            _fileName, getLine(n.line), n.line, n.col,
            (int)std::string("is").size(), msg);
    }

    // Infer `new Set()` / `new Set<>()` from the target declaration type.
    void inferNewGenericType(NewNode& nn, const std::string& target) {
        const auto targetLt = target.find('<');
        if (targetLt == std::string::npos || target.back() != '>') return;

        const std::string nnBase = nn.className.substr(0, nn.className.find('<'));
        const std::string targetBase = target.substr(0, targetLt);
        auto shortName = [](std::string s) {
            while (!s.empty() && (s.back() == '?' || s.back() == '&')) s.pop_back();
            auto ns = s.rfind("::");
            if (ns != std::string::npos) s = s.substr(ns + 2);
            auto dot = s.rfind('.');
            if (dot != std::string::npos) s = s.substr(dot + 1);
            return s;
        };
        if (shortName(nnBase) != shortName(targetBase)) return;

        const bool diamond = nn.className.size() >= 2 &&
                             nn.className.compare(nn.className.size() - 2, 2, "<>") == 0;
        const bool hasExplicitArgs = nn.className.find('<') != std::string::npos && !diamond;
        if (hasExplicitArgs) return;

        std::string args = target.substr(targetLt + 1, target.size() - targetLt - 2);
        nn.className = nnBase + "<" + args + ">";
    }

    // ---- private ?public API ?----
    std::string displayType(std::string t) const {
        // ?
        std::size_t pos = 0;
        while ((pos = t.find("vox_mod_", pos)) != std::string::npos){
            auto end = t.find("::", pos);
            if (end == std::string::npos) break;
            t.erase(pos, end + 2 - pos);
            pos = 0;
        }
        while ((pos = t.find("vox::", pos)) != std::string::npos){
            t.erase(pos, 5);
            pos = 0;
        }
        return t;
    }

    int sourceColumn(int line, const std::string& needle) const {
        std::string text = getLine(line);
        auto p = text.find(needle);
        return p == std::string::npos ? 0 : (int)p;
    }

    [[noreturn]] void privateExposureError(const std::string& msg,
                                           int line,
                                           const std::string& needle) const {
        std::string text = getLine(line);
        int col = sourceColumn(line, needle);
        throw CompileError(EX_TYPE, msg, _fileName, text, line, col,
                           (int)needle.size(), "private type exposure");
    }

    bool typeMentionsPrivate(const std::string& t) const {
        for (const auto& name : _privateClasses){
            if (name.empty()) continue;
            std::size_t pos = 0;
            while ((pos = t.find(name, pos)) != std::string::npos){
                bool beforeOk = (pos == 0) || !(std::isalnum((unsigned char)t[pos-1]) || t[pos-1] == '_');
                std::size_t end = pos + name.size();
                bool afterOk = (end >= t.size()) ||
                               !(std::isalnum((unsigned char)t[end]) || t[end] == '_');
                if (beforeOk && afterOk) return true;
                pos = end;
            }
        }
        return false;
    }

    // ??
    //   ?/ sing X.*? from om X using a?
    //   ?C++ ?ambiguous / redeclaration?
    //   ?g++ ???Vox ?
    void checkImportNameConflicts(const std::shared_ptr<ProgramNode>& program){
        struct Src {
            std::string ns;       //  = ?
            std::string desc;     // ?
            int line = 0;
        };
        std::map<std::string, Src> seen;

        auto add = [&](const std::string& name, const Src& src){
            auto it = seen.find(name);
            if (it != seen.end()){
                const Src& prev = it->second;
                // ?using X.*; from X using a;?
                if (!prev.ns.empty() && prev.ns == src.ns) return;
                // ?checkTopLevel*Duplicates ?
                if (prev.ns.empty() && src.ns.empty()) return;
                int line = src.line > 0 ? src.line : prev.line;
                raise(EX_NAME,
                      "name '" + name + "' is defined more than once:\n"
                      "  - " + prev.desc + "\n"
                      "  - " + src.desc + "\n"
                      "  (hint: rename one of them, or use the qualified name 'Module." + name + "' instead)",
                      line);
            }
            seen[name] = src;
        };

        // 1) ?import ?
        for (const auto& stmt : program->statements){
            if (std::dynamic_pointer_cast<NamespaceNode>(stmt)) continue;
            for (const auto& n : stmt->publicExportedNames()){
                add(n, Src{"", "this file", 0});
            }
        }

        // 2) ?/ from ?
        auto importedAway = [](const NamespaceNode& ns, const std::string& name){
            return std::find(ns.renamedImportNames.begin(), ns.renamedImportNames.end(), name)
                   != ns.renamedImportNames.end();
        };
        for (const auto& stmt : program->statements){
            auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt);
            if (!ns) continue;
            std::string disp = ns->importDisplay.empty() ? ns->name : ns->importDisplay;
            Src s{ns->name, "module '" + disp + "'", ns->importLine};
            if (ns->importAll){
                for (const auto& sub : ns->statements){
                    if (std::dynamic_pointer_cast<NamespaceNode>(sub)) continue;
                    for (const auto& n : sub->publicExportedNames())
                        if (!importedAway(*ns, n)) add(n, s);
                }
            }
            for (const auto& n : ns->importNames)
                if (!importedAway(*ns, n)) add(n, s);
        }
    }

    void checkPrivateExposure(const AstNodePtr& node, bool inPrivate = false){
        if (!node) return;
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (inPrivate || cls->isPrivate) return;
            for (const auto& b : cls->bases){
                if (typeMentionsPrivate(b)){
                    privateExposureError(
                        "public class '" + cls->name + "' inherits private type '" + displayType(b) + "'",
                        cls->line, cls->name);
                }
            }
            for (const auto& f : cls->fields){
                if (f.access != "public") continue;
                if (typeMentionsPrivate(f.typeName)){
                    privateExposureError(
                        "public field '" + cls->name + "." + f.name + "' exposes private type '" + displayType(f.typeName) + "'",
                        f.line, f.name);
                }
            }
            for (const auto& m : cls->methods){
                if (m.access != "public") continue;
                if (!m.isCtor && !m.isDtor && typeMentionsPrivate(m.returnType)){
                    privateExposureError(
                        "public method '" + cls->name + "." + m.name + "' exposes private return type '" + displayType(m.returnType) + "'",
                        m.line, m.name);
                }
                for (const auto& p : m.params){
                    if (typeMentionsPrivate(p.type)){
                        privateExposureError(
                            "public method '" + cls->name + "." + m.name + "' exposes private parameter type '" + displayType(p.type) + "'",
                            m.line, p.name);
                    }
                }
            }
            return;
        }
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (inPrivate || fn->isPrivate || fn->isExtern) return;
            if (fn->returnType != "void" && typeMentionsPrivate(fn->returnType)){
                privateExposureError(
                    "public function '" + fn->name + "' exposes private return type '" + displayType(fn->returnType) + "'",
                    fn->line, fn->name);
            }
            for (const auto& p : fn->params){
                if (typeMentionsPrivate(p.type)){
                    privateExposureError(
                        "public function '" + fn->name + "' exposes private parameter type '" + displayType(p.type) + "'",
                        fn->line, p.name);
                }
            }
            return;
        }
        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            if (inPrivate || var->isPrivate) return;
            if (typeMentionsPrivate(var->typeName)){
                std::string vn = var->names.empty() ? std::string("?") : var->names[0];
                privateExposureError(
                    "public variable '" + vn + "' exposes private type '" + displayType(var->typeName) + "'",
                    var->line, vn);
            }
            return;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            if (inPrivate || ns->isPrivate) return;
            for (const auto& s : ns->statements) checkPrivateExposure(s, false);
            return;
        }
        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements) checkPrivateExposure(s, inPrivate);
        }
    }

    // ---- new ?----
    void checkNewClassExists(NewNode& n){
        std::string fullCls = n.className;
        auto ltPos = fullCls.find('<');
        if (ltPos != std::string::npos) fullCls = fullCls.substr(0, ltPos);

        std::string cls = fullCls;
        auto pos = cls.rfind("::");
        if (pos != std::string::npos) cls = cls.substr(pos + 2);

        if (!_knownClasses.count(cls) && !_knownInterfaces.count(cls)){
            // ??new 
            if (_functionSignatures.count(fullCls) > 0 || _functionSignatures.count(cls) > 0 || 
                _voxFunctionNames.count(fullCls) > 0 || _voxFunctionNames.count(cls) > 0 ||
                _externFunctions.count(cls) > 0) {
                
                int finalLen = n.len > 0 ? n.len : (int)cls.size();
                std::string msg = "'" + cls + "' is a function, not a class.\n"
                                  "  (hint: do not use 'new' before a function call -just write '" + cls + "(...)')";
                
                throw CompileError(EX_NAME, msg, 
                                   _fileName, getLine(n.line), n.line, n.col, finalLen, "function used with 'new'");
            }

            // ??throw CompileError?NewNode ?
            int finalLen = n.len > 0 ? n.len : (int)cls.size();
            throw CompileError(EX_NAME, "class '" + cls + "' is not defined", 
                               _fileName, getLine(n.line), n.line, n.col, finalLen, "class not found");
        }
        // ??abstract ?
        if (_abstractClassMethods.count(cls)){
            int finalLen = n.len > 0 ? n.len : (int)cls.size();
            throw CompileError(EX_TYPE, "cannot instantiate abstract class '" + cls + "'", 
                               _fileName, getLine(n.line), n.line, n.col, finalLen, "abstract class");
        }
        // ?interface ?
        if (_knownInterfaces.count(cls) && !_knownClasses.count(cls)){
            int finalLen = n.len > 0 ? n.len : (int)cls.size();
            throw CompileError(EX_TYPE, "cannot instantiate interface '" + cls + "'", 
                               _fileName, getLine(n.line), n.line, n.col, finalLen, "interface");
        }
    }

    // ==================== 1?====================

    struct BuiltinMethodSig {
        int minArgs;
        int maxArgs;   // -1 = ?
    };

    static const std::map<std::string,
        std::map<std::string, BuiltinMethodSig>>& builtinMethodTable()
    {
        static const std::map<std::string,
            std::map<std::string, BuiltinMethodSig>> table = {
            {"string", {
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"substr",     {1, 2}},
                {"find",       {1, 1}},
                {"toDouble",   {0, 0}},
                {"toInt64",    {0, 0}},
                {"toInt",      {0, 0}},
                {"hash",       {0, 0}},
                {"toUpper",    {0, 0}},
                {"toLower",    {0, 0}},
                {"trim",       {0, 0}},
                {"trimStart",  {0, 0}},
                {"trimEnd",    {0, 0}},
                {"startsWith", {1, 1}},
                {"endsWith",   {1, 1}},
                {"contains",   {1, 1}},
                {"indexOf",    {1, 1}},
                {"lastIndexOf",{1, 1}},
                {"replace",    {2, 2}},
                {"split",      {1, 1}},
                {"charCount",  {0, 0}},
                {"charAt",     {1, 1}},
                {"byteSize",   {0, 0}},
                {"byteAt",     {1, 1}},
                {"padLeft",    {1, 2}},
                {"padRight",   {1, 2}},
                {"repeat",     {1, 1}},
                {"reverse",    {0, 0}},
                {"insert",     {2, 2}},
                {"erase",      {2, 2}},
                {"codeAt",     {1, 1}},
                {"format",     {0, -1}},   // 0 ?
                {"byteSubstr", {1, 2}},
                {"slice",      {0, 3}},
            }},
            {"List", {
                {"add",        {1, 1}},
                {"remove",     {1, 1}},
                {"insert",     {2, 2}},
                {"clear",      {0, 0}},
                {"indexOf",    {1, 1}},
                {"contains",   {1, 1}},
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"join",       {1, 1}},
                {"at",         {1, 1}},
                {"slice",      {0, 3}},
                {"extend",     {1, 1}},
                {"any",        {0, 1}},
                {"all",        {0, 1}},
                {"each",       {1, 1}},
                {"map",        {1, 1}},
                {"swap",       {1, 2}},
                {"pop",        {0, 1}},
            }},
            {"Dict", {
                {"add",        {2, 2}},
                {"remove",     {1, 1}},
                {"clear",      {0, 0}},
                {"indexOf",    {1, 1}},
                {"contains",   {1, 1}},
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"get",        {2, 2}},
                {"keys",       {0, 0}},
                {"values",     {0, 0}},
                {"at",         {1, 1}},
            }},
            {"any", {
                {"toString",   {0, 0}},
                {"typeName",   {0, 0}},
                {"read",       {1, 1}},
                {"write",      {2, 2}},
                {"call",       {1, -1}},
                {"destroy",    {0, 0}},
                {"isNull",     {0, 0}},
                {"truthy",     {0, 0}},
                // String y ?
                {"toUpper",    {0, 0}},
                {"toLower",    {0, 0}},
                {"trim",       {0, 0}},
                {"trimStart",  {0, 0}},
                {"trimEnd",    {0, 0}},
                {"startsWith", {1, 1}},
                {"endsWith",   {1, 1}},
                {"contains",   {1, 1}},
                {"indexOf",    {1, 1}},
                {"lastIndexOf",{1, 1}},
                {"replace",    {2, 2}},
                {"split",      {1, 1}},
                {"charCount",  {0, 0}},
                {"charAt",     {1, 1}},
                {"byteSize",   {0, 0}},
                {"byteAt",     {1, 1}},
                {"padLeft",    {1, 2}},
                {"padRight",   {1, 2}},
                {"repeat",     {1, 1}},
                {"reverse",    {0, 0}},
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"insert",     {2, 2}},
                {"erase",      {2, 2}},
                {"codeAt",     {1, 1}},
                {"format",     {0, -1}},
                {"join",       {1, 1}},
                // Any ?
                {"add",        {1, 1}},
                {"sub",        {1, 1}},
                {"mul",        {1, 1}},
                {"div",        {1, 1}},
                {"mod",        {1, 1}},
                {"neg",        {0, 0}},
                {"get",        {1, 2}},
                //NOTE - List / Dict
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"contains",   {1, 1}},
                {"keys",       {0, 0}},
                {"values",     {0, 0}},
                {"at",         {1, 1}},
                // add  1 ?2
                {"add",        {1, 2}},
            }},
        };
        return table;
    }

    // ?ist<int> / FinalList<int> ?"List"?
    //    Dict<K,V> / FinalDict<K,V> ?"Dict"???
    static std::string normalizeBuiltinType(const std::string& t) {
        if (t.empty() || t == "?") return "";
        if (t == "string" || t == "any") return t;

        std::string base = t;
        auto lt = base.find('<');
        if (lt != std::string::npos) base = base.substr(0, lt);

        auto ns = base.rfind("::");
        if (ns != std::string::npos) base = base.substr(ns + 2);

        if (base == "List" || base == "FinalList") return "List";
        if (base == "Dict" || base == "FinalDict") return "Dict";
        return "";
    }

    // ---- ?----
    void checkCallArgCount(CallNode& call){
        std::string name;

        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            // self ???
            AstNodePtr obj = m->object;
            while (auto mm = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
                obj = mm->object;
            }
            if (std::dynamic_pointer_cast<SelfNode>(obj)){
                return;
            }

            // ???"Window.fill"
            std::string cls = inferReceiverClass(m->object);
            if (cls.empty()) return;      // ???
            name = cls + "." + m->member;
        } else {
            name = callCalleeName(call.callee);
            if (name.empty()) return;
        }

        const auto* sigsPtr = findSignatureList(name);
        if (!sigsPtr) return;

        const auto& allSigs = *sigsPtr;
        if (allSigs.empty()) return;

        bool anyCountOk = false;
        std::size_t minC = SIZE_MAX, maxC = 0;

        for (const auto& sig : allSigs){
            std::size_t sMin = 0, sMax = 0;
            bool hasVar = false;
            for (const auto& p : sig){
                if (p.isVariadic){ hasVar = true; continue; }
                sMax++;
                if (!p.defaultValue) sMin++;
            }
            if (hasVar) sMax = SIZE_MAX;
            if (call.args.size() >= sMin && call.args.size() <= sMax){
                anyCountOk = true;
                break;
            }
            if (sMin < minC) minC = sMin;
            if (sMax > maxC) maxC = sMax;
        }
        if (anyCountOk) return;

        std::string msg;
        if (maxC == SIZE_MAX){
            msg = "'" + name + "' expects at least " + std::to_string(minC)
                + " argument(s), but " + std::to_string(call.args.size()) + " given";
        } else if (minC == maxC){
            msg = "'" + name + "' expects " + std::to_string(minC)
                + " argument(s), but " + std::to_string(call.args.size()) + " given";
        } else {
            msg = "'" + name + "' expects " + std::to_string(minC)
                + " to " + std::to_string(maxC)
                + " argument(s), but " + std::to_string(call.args.size()) + " given";
        }
        throwAtLine(EX_ARGUMENT, msg, call.line);
    }

    void checkNewArgs(NewNode& n){
        std::string cls = n.className;

        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) {
            cls = cls.substr(0, ltPos);
        }

        const auto* selected = selectNewSignature(n);
        // ????
        if (!selected) {
            selected = selectNewSignature(n, /*checkTypes=*/false);
        }
        if (!selected) {
            return;
        }

        const auto& params = *selected;

        // resolveNewParams() ?
        // ?
        std::size_t count = std::min(n.args.size(), params.size());

        for (std::size_t i = 0; i < count; ++i) {
            if (params[i].isVariadic) {
                break;
            }

            std::string actual = inferExprType(n.args[i]);
            std::string expected = params[i].type;

            if (!isAssignable(actual, expected)) {
                std::string shownClass = displayTypeName(cls);
                std::string shownExpected = displayTypeName(expected);
                std::string shownActual = displayTypeName(actual);

                throwAtLine(
                    EX_TYPE,
                    "constructor of '" + shownClass +
                    "' argument " + std::to_string(i + 1) +
                    " ('" + params[i].name + "') must be '" +
                    shownExpected + "', not '" + shownActual + "'",
                    n.line
                );
            }
        }
    }

    // ?new 
    // new window.Window(width=800, iconPath0="")
    //                              ^^^^^^^^^
    std::pair<int, int> locateNewNamedArgument(
        const NewNode& node,
        const std::string& argumentName) const
    {
        std::string line = getLine(node.line);
        if (line.empty() || argumentName.empty()){
            return {0, 1};
        }

        std::size_t searchFrom = 0;

        // ?NewNode ?
        if (node.col >= 0 && node.col < (int)line.size()){
            searchFrom = static_cast<std::size_t>(node.col);
        }

        while (searchFrom < line.size()){
            std::size_t pos = line.find(argumentName, searchFrom);
            if (pos == std::string::npos){
                break;
            }

            // ?
            bool leftOk =
                pos == 0 ||
                !(std::isalnum(static_cast<unsigned char>(line[pos - 1])) ||
                  line[pos - 1] == '_');

            std::size_t after = pos + argumentName.size();

            bool rightOk =
                after >= line.size() ||
                !(std::isalnum(static_cast<unsigned char>(line[after])) ||
                  line[after] == '_');

            if (leftOk && rightOk){
                // ?'='?
                std::size_t p = after;
                while (p < line.size() &&
                       (line[p] == ' ' || line[p] == '\t')){
                    ++p;
                }

                if (p < line.size() && line[p] == '='){
                    return {
                        static_cast<int>(pos),
                        static_cast<int>(argumentName.size())
                    };
                }
            }

            searchFrom = pos + argumentName.size();
        }

        return {0, 1};
    }

    // ---- new ?----
    void checkNewArgCount(NewNode& n){
        std::string cls = n.className;

        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) {
            cls = cls.substr(0, ltPos);
        }

        // ?
        // ?
        if (selectNewSignature(n)) {
            return;
        }

        // ??/ ?/ ?
        //   ?checkNewArgs()??N ?X?Y"?
        if (selectNewSignature(n, /*checkTypes=*/false)) {
            return;
        }

        const auto* sigsPtr = findSignatureList(cls);

        std::string shownClass = displayTypeName(cls);

        if (!sigsPtr || sigsPtr->empty()){
            if (!n.args.empty()){
                throwAtLine(
                    EX_ARGUMENT,
                    "class '" + shownClass +
                    "' has no constructor, but " +
                    std::to_string(n.args.size()) +
                    " argument(s) were given",
                    n.line
                );
            }
            return;
        }

        // ?
        // 1?
        std::set<std::string> knownNames;

        for (const auto& sig : *sigsPtr) {
            for (const auto& p : sig) {
                knownNames.insert(p.name);
            }
        }

        for (const auto& arg : n.args) {
            if (auto named = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                if (!knownNames.count(named->name)) {
                    throwAtLine(
                        EX_ARGUMENT,
                        "constructor of '" + shownClass +
                        "' has no argument named '" + named->name + "'",
                        n.line,
                        named->name
                    );
                }
            }
        }

        // ?
        // ?
        for (const auto& sig : *sigsPtr) {
            std::set<std::string> suppliedNames;

            for (const auto& arg : n.args) {
                if (auto named = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                    suppliedNames.insert(named->name);
                }
            }

            for (const auto& p : sig) {
                if (p.isVariadic || p.defaultValue) {
                    continue;
                }

                if (!suppliedNames.count(p.name)) {
                    bool hasPositional = false;
                    for (const auto& arg : n.args) {
                        if (!std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                            hasPositional = true;
                            break;
                        }
                    }

                    if (!hasPositional) {
                        throwAtLine(
                            EX_ARGUMENT,
                            "constructor of '" + shownClass +
                            "' missing required argument '" + p.name + "'",
                            n.line
                        );
                    }
                }
            }
        }

        throwAtLine(
            EX_ARGUMENT,
            "no matching constructor for '" + shownClass + "'",
            n.line
        );
    }

    // ---- ?----
    void emitUnusedVarWarnings(){
        for (const auto& kv : _varDeclLine){
            const std::string& nm = kv.first;
            if (nm.empty() || nm[0] == '_') continue;   // ?
            if (_varUsed.count(nm)) continue;
            // ??
            // ?unused?
            if (_globalVarNames.count(nm) || _moduleVarOwners.count(nm)) continue;
            warn(kv.second,
                 "'" + nm + "' is never used",
                 inferCol(kv.second, nm),
                 static_cast<int>(nm.size()));
        }
    }

    // ==================== ?====================

    //  deps
    void addTypeDep(const std::string& typeName, std::set<std::string>& deps) const {
        if (typeName.empty()) return;

        // ?
        std::string base = typeName;
        auto lt = base.find('<');
        if (lt != std::string::npos) base = base.substr(0, lt);

        // trim
        while (!base.empty() && (base.front() == ' ' || base.front() == '\t'))
            base.erase(base.begin());
        while (!base.empty() && (base.back() == ' ' || base.back() == '\t'))
            base.pop_back();

        if (base.empty()) return;

        // ?"vox_mod_X::Yyy" ??ns ?
        auto colon = base.find("::");
        if (colon != std::string::npos) {
            std::string ns = base.substr(0, colon);
            if (!ns.empty()) deps.insert(ns);
            return;
        }

        // ?"edit.Literal" / "window.ui.Button" ??
        auto dot = base.find('.');
        if (dot != std::string::npos){
            std::string ns = base.substr(0, dot);
            if (!ns.empty()){
                deps.insert(ns);
                auto aliasIt = _namespaceAliases.find(ns);
                if (aliasIt != _namespaceAliases.end() && !aliasIt->second.empty()){
                    deps.insert(aliasIt->second);
                }
            }
            return;
        }

        // ???_classToNamespace?namespace?
        auto it = _classToNamespace.find(base);
        if (it != _classToNamespace.end()) {
            for (const auto& ns : it->second){
                if (!ns.empty()) deps.insert(ns);
            }
        }

        // ?
        if (lt != std::string::npos && !typeName.empty() && typeName.back() == '>') {
            std::string inner = typeName.substr(lt + 1, typeName.size() - lt - 2);
            int depth = 0;
            std::size_t start = 0;
            for (std::size_t i = 0; i <= inner.size(); ++i) {
                char c = (i < inner.size()) ? inner[i] : ',';
                if (c == '<') depth++;
                else if (c == '>') depth--;
                else if (c == ',' && depth == 0) {
                    std::string part = inner.substr(start, i - start);
                    while (!part.empty() && part.front() == ' ') part.erase(part.begin());
                    while (!part.empty() && part.back() == ' ') part.pop_back();
                    addTypeDep(part, deps);
                    start = i + 1;
                }
            }
        }
    }

    // ??ConstraintSet ?
    void addConstraintDep(const std::optional<ConstraintSet>& c,
                        std::set<std::string>& deps) const {
        if (!c.has_value()) return;
        for (const auto& item : c->items) {
            addTypeDep(item.className, deps);
        }
    }

    // ?node ?namespace?node ?
    void collectNsDepsRec(const AstNodePtr& node,
                        std::set<std::string>& deps,
                        bool isRoot)
    {
        if (!node) return;

        // ??NamespaceNode ?namespace 
        // ?namespace ?
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
            for (const auto& s : ns->statements) {
                collectNsDepsRec(s, deps, false);
            }
            return;
        }

        // ?
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)) {
            for (const auto& b : cls->bases) addTypeDep(b, deps);
            for (const auto& f : cls->fields) {
                addTypeDep(f.typeName, deps);
                addConstraintDep(f.constraint, deps);                   // ??
                if (f.init) collectNsDepsRec(f.init, deps, false);
            }
            for (const auto& s : cls->signals) {
                for (const auto& p : s.params){
                    addTypeDep(p.type, deps);
                    addConstraintDep(p.constraint, deps);               // ??
                }
            }
            for (const auto& m : cls->methods) {
                addTypeDep(m.returnType, deps);
                for (const auto& p : m.params) {
                    addTypeDep(p.type, deps);
                    addConstraintDep(p.constraint, deps);               // ??
                    if (p.defaultValue) collectNsDepsRec(p.defaultValue, deps, false);
                }
                if (m.body) collectNsDepsRec(m.body, deps, false);
            }
            return;
        }

        // ?
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)) {
            addTypeDep(fn->returnType, deps);
            for (const auto& p : fn->params) {
                addTypeDep(p.type, deps);
                addConstraintDep(p.constraint, deps);                   // ??
                if (p.defaultValue) collectNsDepsRec(p.defaultValue, deps, false);
            }
            if (fn->body) collectNsDepsRec(fn->body, deps, false);
            return;
        }

        // ?
        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)) {
            addTypeDep(var->typeName, deps);
            for (const auto& v : var->values) {
                if (v) collectNsDepsRec(v, deps, false);
            }
            return;
        }

        // new
        if (auto nn = std::dynamic_pointer_cast<NewNode>(node)) {
            addTypeDep(nn->className, deps);
            for (const auto& a : nn->args) collectNsDepsRec(a, deps, false);
            return;
        }

        // cast
        if (auto cn = std::dynamic_pointer_cast<CastNode>(node)) {
            addTypeDep(cn->targetType, deps);
            if (cn->expr) collectNsDepsRec(cn->expr, deps, false);
            if (cn->extraArg) collectNsDepsRec(cn->extraArg, deps, false);
            return;
        }

        // is
        if (auto isn = std::dynamic_pointer_cast<IsNode>(node)) {
            addTypeDep(isn->targetType, deps);
            if (isn->expr) collectNsDepsRec(isn->expr, deps, false);
            return;
        }

        // lambda
        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)) {
            addTypeDep(lam->returnType, deps);
            for (const auto& p : lam->params){
                addTypeDep(p.type, deps);
                addConstraintDep(p.constraint, deps);                   // ?lambda ?
            }
            if (lam->body) collectNsDepsRec(lam->body, deps, false);
            return;
        }

        // ?
        for (const auto& c : getChildren(node)) {
            collectNsDepsRec(c, deps, false);
        }
    }

    // ?program ?NamespaceNode ?
    void reorderNamespaces(const std::shared_ptr<ProgramNode>& program) {
        struct NsInfo {
            std::size_t originalIdx;
            std::shared_ptr<NamespaceNode> node;
            std::set<std::string> deps;
        };
        std::vector<NsInfo> nsList;
        std::map<std::string, std::size_t> nsIndex;

        for (std::size_t i = 0; i < program->statements.size(); ++i) {
            auto ns = std::dynamic_pointer_cast<NamespaceNode>(
                program->statements[i]);
            if (!ns) continue;
            if (nsIndex.count(ns->name)) continue;   // ?
            nsIndex[ns->name] = nsList.size();
            nsList.push_back({i, ns, {}});
        }

        if (nsList.empty()) return;

        // S?
        for (auto& info : nsList) {
            collectNsDepsRec(info.node, info.deps, /*isRoot=*/true);
            // ?internalUsingsing namespace X;` ?X ?
            for (const auto& u : info.node->internalUsings) {
                info.deps.insert(u);
            }
            // ??from ing X::name;?X ?
            for (const auto& un : info.node->internalUsingNames) {
                info.deps.insert(un.first);
            }
            info.deps.erase(info.node->name);        // ?
            std::set<std::string> valid;
            for (const auto& d : info.deps) {
                if (nsIndex.count(d)) valid.insert(d);
            }
            info.deps = std::move(valid);
        }

        // ?dep ?dependents
        std::map<std::string, std::vector<std::string>> adj;
        std::map<std::string, int> indeg;
        for (const auto& info : nsList) {
            indeg[info.node->name] = (int)info.deps.size();
            for (const auto& d : info.deps) {
                adj[d].push_back(info.node->name);
            }
        }

        // Kahn ?
        auto byOriginalOrder = [&](const std::string& a, const std::string& b){
            return nsIndex[a] < nsIndex[b];
        };

        std::vector<std::string> ready;
        for (const auto& info : nsList) {
            if (indeg[info.node->name] == 0) ready.push_back(info.node->name);
        }
        std::sort(ready.begin(), ready.end(), byOriginalOrder);

        std::vector<std::string> sorted;
        std::set<std::string> visited;
        while (!ready.empty()) {
            std::string cur = ready.front();
            ready.erase(ready.begin());
            if (!visited.insert(cur).second) continue;
            sorted.push_back(cur);
            for (const auto& nb : adj[cur]) {
                if (--indeg[nb] == 0) {
                    ready.push_back(nb);
                    std::sort(ready.begin(), ready.end(), byOriginalOrder);
                }
            }
        }

        // ?+ ?
        for (const auto& info : nsList) {
            if (!visited.count(info.node->name)) {
                sorted.push_back(info.node->name);
            }
        }


        // ?NamespaceNode ?
        std::vector<AstNodePtr> others;
        for (const auto& stmt : program->statements) {
            if (!std::dynamic_pointer_cast<NamespaceNode>(stmt)) {
                others.push_back(stmt);
            }
        }

        std::map<std::string, std::shared_ptr<NamespaceNode>> nsMap;
        for (const auto& info : nsList) nsMap[info.node->name] = info.node;

        program->statements.clear();
        for (const auto& name : sorted) {
            program->statements.push_back(nsMap[name]);
        }
        for (const auto& stmt : others) {
            program->statements.push_back(stmt);
        }

        if (!_warnings.empty() || true) { /* ?*/ }
    }

    static int utf8DisplayWidth(const std::string& text, std::size_t start = 0) {
        int width = 0;

        for (std::size_t i = start; i < text.size();) {
            unsigned char c = static_cast<unsigned char>(text[i]);

            if (c < 0x80) {
                // ASCII?
                ++width;
                ++i;
            } else if ((c & 0xE0) == 0xC0 && i + 1 < text.size()) {
                // ?UTF-8 ?
                ++width;
                i += 2;
            } else if ((c & 0xF0) == 0xE0 && i + 2 < text.size()) {
                // ?UTF-8 ?
                width += 2;
                i += 3;
            } else if ((c & 0xF8) == 0xF0 && i + 3 < text.size()) {
                // ?UTF-8 ?
                width += 2;
                i += 4;
            } else {
                // ?UTF-8?
                ++width;
                ++i;
            }
        }

        return width;
    }

    // ---- ?----
    void checkUnreachable(const AstNodePtr& node) {
        if (!node) return;

        // ?namespace?/ ?warning
        if (std::dynamic_pointer_cast<NamespaceNode>(node)) return;

        if (auto blk = std::dynamic_pointer_cast<BlockNode>(node)) {
            for (std::size_t i = 0; i < blk->statements.size(); ++i) {
                auto s = blk->statements[i];

                if (std::dynamic_pointer_cast<ReturnNode>(s) ||
                    std::dynamic_pointer_cast<RaiseNode>(s) ||
                    std::dynamic_pointer_cast<BreakNode>(s) ||
                    std::dynamic_pointer_cast<ContinueNode>(s)) {

                    if (i + 1 < blk->statements.size()) {
                        const auto& unreachable = blk->statements[i + 1];
                        int ln = nodeLine(unreachable);

                        if (ln > 0) {
                            std::string sourceLine = getLine(ln);
                            int col = inferCol(ln);

                            int len = 1;
                            if (!sourceLine.empty() &&
                                col >= 0 &&
                                col < static_cast<int>(sourceLine.size())) {
                                len = utf8DisplayWidth(sourceLine, static_cast<std::size_t>(col));
                            }

                            warn(ln, "unreachable code", col, len);
                        }
                    }

                    break;
                }
            }
        }

        for (const auto& c : getChildren(node)) {
            checkUnreachable(c);
        }
    }

    // ??NullNode
    //   ?
    //     T x = null;
    //     T x = cond ? null : y;
    //     T x = cond ? y : null;
    //     x = null;   (x ?
    //     self.field = null;
    //     return null;
    void propagateNullType(const AstNodePtr& node, const std::string& typeName){
        if (!node) return;
        if (typeName.empty() || typeName == "?" || typeName == "any") return;

        if (auto nn = std::dynamic_pointer_cast<NullNode>(node)){
            nn->explicitType = typeName;
            return;
        }
        if (auto tn = std::dynamic_pointer_cast<TernaryNode>(node)){
            propagateNullType(tn->thenExpr, typeName);
            propagateNullType(tn->elseExpr, typeName);
            return;
        }
        // ?
        if (auto ae = std::dynamic_pointer_cast<AssignExprNode>(node)){
            if (ae->finalExpr) propagateNullType(ae->finalExpr, typeName);
            return;
        }
    }

    // ---- ?----
    void checkConstantDivByZero(BinaryNode& n){
        if (n.op != TokenType::Div && n.op != TokenType::Mod) return;
        bool isZero = false;
        if (auto num = std::dynamic_pointer_cast<NumberNode>(n.right)){
            if (num->value == 0) isZero = true;
        } else if (auto fl = std::dynamic_pointer_cast<FloatNode>(n.right)){
            if (fl->value == 0.0) isZero = true;
        }
        if (isZero){
            // ??'/' ?'%' ?col ?parseMultiplicative ?opTok.col?
            const char* what = (n.op == TokenType::Mod)
                               ? "modulo by zero" : "division by zero";
            throw CompileError(EX_ZERO_DIVISION, what,
                _fileName, getLine(n.line), n.line, n.col,
                1, what);
        }
    }

    void collectCheckScopeVariables(const AstNodePtr& node, std::map<std::string, std::string>& scope) {
        if (!node) return;

        if (auto vd =
                std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& name : vd->names){
                scope[name] = vd->typeName;
            }
            return;
        }

        if (auto ns =
                std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& stmt : ns->statements){
                collectCheckScopeVariables(stmt, scope);
            }
            return;
        }

        if (auto program =
                std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& stmt : program->statements){
                collectCheckScopeVariables(stmt, scope);
            }
        }
    }

    void typeCheckExpr(const AstNodePtr& node, bool asCallee = false, bool inBoolContext = false){
        if (!node) return;

        // ?`(Pipe p = ..., p)`
        //   ?
        if (auto n = std::dynamic_pointer_cast<DeclExprNode>(node)){
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});

            for (const auto& d : n->decls){
                typeCheckStmt(d);
            }
            typeCheckExpr(n->result);

            n->resultType = inferExprType(n->result);

            _constScopeStack.pop_back();
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            return;
        }

        if (auto n = std::dynamic_pointer_cast<RefArgNode>(node)){
            auto markListTarget = [&]() {
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(n->target)) {
                    std::string objectType = inferExprType(ix->object);
                    if (objectType.rfind("List<", 0) == 0) {
                        n->listIndexTarget = true;
                        n->listObject = ix->object;
                        n->listIndex = ix->index;
                    }
                }
            };
            if (n->isCallArgument) {
                typeCheckExpr(n->target);
                markListTarget();
                return;
            }
            if (!isPointModuleImported()) {
                throwAtPos(EX_NAME,
                    "'ref' address-of expression requires the Point class from Code/point. "
                    "Import it with 'from Code/point using Point' (or 'using Code.point.*')",
                    n->srcLine > 0 ? n->srcLine : 1,
                    n->srcCol >= 0 ? n->srcCol : 0,
                    n->srcLen > 0 ? n->srcLen : 3);
            }
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->target)){
                v->isAddressTarget = true;
            } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->target)){
                m->isAddressTarget = true;
            }
            // Taking a mutable pointer to const storage is not allowed.
            int targetLine = 0;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->target)) targetLine = v->line;
            else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->target)) targetLine = m->line;
            else if (auto ix = std::dynamic_pointer_cast<IndexNode>(n->target)) targetLine = ix->line;
            checkConstTarget(n->target, targetLine);
            typeCheckExpr(n->target);
            markListTarget();
            return;
        }

        if (auto h = std::dynamic_pointer_cast<HasAttrNode>(node)){
            typeCheckExpr(h->object);
            typeCheckExpr(h->attrExpr);
            const std::string attrType = inferExprType(h->attrExpr);
            if (!attrType.empty() && attrType != "?" && attrType != "any" && attrType != "string"){
                throwAtPos(EX_TYPE,
                    "'isHasAttr' attribute name must be a string, not '"
                    + displayTypeName(attrType) + "'",
                    h->line, h->col, 9);
            }
            return;
        }

        if (auto n = std::dynamic_pointer_cast<AwaitNode>(node)){
            typeCheckExpr(n->expr);

            // ?ait run(lambda) ?lambda ?any ?body ?
            if (auto call = std::dynamic_pointer_cast<CallNode>(n->expr)){
                if (call->templateArgs.empty() && !call->args.empty()){
                    std::string callee = callCalleeName(call->callee);
                    bool isRun = (callee == "run")
                              || (callee.size() >= 4 && callee.compare(callee.size()-4, 4, ".run") == 0)
                              || (callee.size() >= 5 && callee.compare(callee.size()-5, 5, "::run") == 0);
                    if (isRun){
                        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(call->args[0])){
                            std::string ret = lam->returnType;
                            if (ret == "any" || ret.empty()){
                                // ?lambda body ?ReturnNode 
                                std::function<AstNodePtr(const AstNodePtr&)> findRet =
                                    [&](const AstNodePtr& nd) -> AstNodePtr {
                                        if (!nd) return nullptr;
                                        if (auto r = std::dynamic_pointer_cast<ReturnNode>(nd)){
                                            return r->expression;
                                        }
                                        if (std::dynamic_pointer_cast<LambdaNode>(nd)) return nullptr;
                                        for (const auto& c : getChildren(nd)){
                                            if (auto found = findRet(c)) return found;
                                        }
                                        return nullptr;
                                    };
                                auto retExpr = findRet(lam->body);
                                if (retExpr){
                                    ret = inferExprType(retExpr);
                                }
                            }
                            call->templateArgs.push_back(ret.empty() ? "any" : ret);
                        }
                    }
                }
            }
            return;
        }

        if (auto n = std::dynamic_pointer_cast<CastNode>(node)){
            typeCheckExpr(n->expr);
            
            // ??list/tuple ?
            propagateListLiteralType(n->expr, n->targetType);
            propagateNullType(n->expr, n->targetType);

            std::string actual = inferExprType(n->expr);
            std::string expected = n->targetType;

            // ??tuple ?List
            if ((expected.rfind("List<", 0) == 0 || expected.rfind("FinalList<", 0) == 0) 
                && actual.rfind("tuple<", 0) == 0) {
                n->isTupleToList = true;
            }
            
            // ??
            if (n->isTupleToList) {
                // ?tuple ?List
                auto tupleTypes = extractTypeArgs(actual);
                auto listTypes = extractTypeArgs(expected);
                if (listTypes.size() == 1) {
                    std::string elemType = listTypes[0];
                    for (const auto& tType : tupleTypes) {
                        if (!typeCompatible(tType, elemType)) {
                            int finalLen = n->len > 0 ? n->len : (int)expected.size();
                            throw CompileError(EX_TYPE, 
                                "cannot cast '" + actual + "' to '" + expected + "' because element types do not match", 
                                _fileName, getLine(n->line), n->line, n->col, finalLen, "type mismatch");
                        }
                    }
                }
            }

            // ????_list_ / _dict_ / _finalList_ / _finalDict_
            {
                std::string shortActual = lastTypeSegment(actual);
                auto adot = shortActual.rfind('.');
                if (adot != std::string::npos) shortActual = shortActual.substr(adot + 1);
                auto clsIt = _classMembers.find(shortActual);
                if (clsIt != _classMembers.end()) {
                    std::string magic;
                    if (expected.rfind("List<", 0) == 0)            magic = "_list_";
                    else if (expected.rfind("FinalList<", 0) == 0)   magic = "_finalList_";
                    else if (expected.rfind("Dict<", 0) == 0)        magic = "_dict_";
                    else if (expected.rfind("FinalDict<", 0) == 0)   magic = "_finalDict_";
                    if (!magic.empty() && clsIt->second.count(magic) == 0) {
                        int finalLen = n->len > 0 ? n->len : (int)expected.size();
                        throw CompileError(EX_TYPE,
                            "cannot cast '" + actual + "' to '" + expected +
                            "'; class '" + shortActual + "' does not define " + magic + "()",
                            _fileName, getLine(n->line), n->line, n->col, finalLen, "invalid cast");
                    }
                }
            }

            // ????int ?list?
            //   ?static_cast<List<int>>(x)?C++ ?
            {
                bool actualIsBasic = (actual == "int" || actual == "string" ||
                                      actual == "bool" || actual == "char" ||
                                      actual == "float" || actual == "double" ||
                                      isIntegerType(actual));
                bool expectedIsContainer =
                    (expected.rfind("List<", 0) == 0 ||
                     expected.rfind("FinalList<", 0) == 0 ||
                     expected.rfind("Dict<", 0) == 0 ||
                     expected.rfind("FinalDict<", 0) == 0 ||
                     expected.rfind("tuple<", 0) == 0);
                if (actualIsBasic && expectedIsContainer) {
                    std::string msg = "cannot cast '" + actual + "' to '" + expected
                                    + "'; a primitive value cannot become a container";
                    int finalLen = n->len > 0 ? n->len : (int)expected.size();
                    throw CompileError(EX_TYPE, msg,
                        _fileName, getLine(n->line), n->line,
                        n->col, finalLen, "invalid cast");
                }
            }
            
            return;
        }

        // ================= AssignExprNode =================
        if (auto n = std::dynamic_pointer_cast<AssignExprNode>(node)){
            for (auto& p : n->assigns){
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(p.target)){
                    ix->isAssignmentTarget = true;
                }
                if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(p.target)){
                    ma->isAssignmentTarget = true;
                }
                if (auto vn = std::dynamic_pointer_cast<VariableNode>(p.target)){
                    vn->isAssignmentTarget = true;
                }
                if (p.target) typeCheckExpr(p.target);
                if (p.op != "=") {
                    if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(p.target)) {
                        if (ma->accessor && !ma->accessorRaw && !ma->accessor->read) {
                            throwAtPos(EX_NAME,
                                "field '" + ma->member + "' is write-only: cannot read it in a compound assignment",
                                ma->line, ma->col, (int)ma->member.size());
                        }
                    }
                    if (auto vn = std::dynamic_pointer_cast<VariableNode>(p.target)) {
                        if (vn->accessor && !vn->accessorRaw && !vn->accessor->read) {
                            throwAtPos(EX_NAME,
                                "variable '" + vn->name + "' is write-only: cannot read it in a compound assignment",
                                vn->line, vn->col, (int)vn->name.size());
                        }
                    }
                }
                if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(p.target)){
                    ma->isAssignmentTarget = false;
                }
                if (auto vn = std::dynamic_pointer_cast<VariableNode>(p.target)){
                    vn->isAssignmentTarget = false;
                }
                if (p.value) typeCheckExpr(p.value);
                checkConstTarget(p.target, p.line);

                // write-only friend: assignment result may not be used as a value
                if (_inAppendContext) {
                    if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(p.target)) {
                        if (std::dynamic_pointer_cast<OtherNode>(m->object)) {
                            auto fit = _appendFriendInfo.find(_currentAppendHostClass);
                            if (fit != _appendFriendInfo.end()) {
                                bool explicitPerm = false;
                                FriendPermission fp{true, true};
                                std::string friendName;
                                if (fit->second.hasWildcardPerm) {
                                    explicitPerm = true; fp = fit->second.wildcardPerm; friendName = "*";
                                } else {
                                    auto mp = fit->second.perms.find(m->member);
                                    if (mp != fit->second.perms.end()) { explicitPerm = true; fp = mp->second; friendName = m->member; }
                                    else {
                                        auto mm = fit->second.perms.find(_currentAppendMethodName);
                                        if (mm != fit->second.perms.end()) { explicitPerm = true; fp = mm->second; friendName = _currentAppendMethodName; }
                                    }
                                }
                                if (explicitPerm && !fp.read && fp.write) {
                                    throwAtPos(EX_NAME,
                                        "friend '" + friendName + "' is write-only: cannot use the result of assignment to '" +
                                        m->member + "' inside Append method '" + _currentAppendMethodName + "'",
                                        m->line, m->col, (int)m->member.size());
                                }
                            }
                        }
                    }
                }

                // ??
                std::string lhsType;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(p.target)){
                    std::string nm = v->name;
                    if (nm.size() > 6 && nm.compare(0, 6, "vox_g_") == 0){
                        nm = nm.substr(6);
                    }
                    for (auto it = _typeScopeStack.rbegin();
                         it != _typeScopeStack.rend(); ++it){
                        auto f = it->find(nm);
                        if (f != it->end()){ lhsType = f->second; break; }
                    }
                } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(p.target)){
                    std::string ownerClass;
                    if (std::dynamic_pointer_cast<SelfNode>(m->object) &&
                        !_currentClassName.empty()) {
                        ownerClass = _currentClassName;
                    } else if (_inAppendContext &&
                               std::dynamic_pointer_cast<OtherNode>(m->object)) {
                        ownerClass = _currentAppendHostClass;
                    } else if (m->object) {
                        std::string objType = inferExprType(m->object);
                        while (!objType.empty() &&
                               (objType.back() == '?' || objType.back() == '&')) {
                            objType.pop_back();
                        }
                        auto lt = objType.find('<');
                        if (lt != std::string::npos) objType = objType.substr(0, lt);
                        auto ns = objType.rfind("::");
                        ownerClass = (ns == std::string::npos)
                                     ? objType : objType.substr(ns + 2);
                    }
                    if (!ownerClass.empty()) {
                        auto fit = _classFieldTypes.find(ownerClass);
                        if (fit != _classFieldTypes.end()){
                            auto ft = fit->second.find(m->member);
                            if (ft != fit->second.end()) lhsType = ft->second;
                        }
                    }
                }

                if (!lhsType.empty() && lhsType != "?" && lhsType != "any" && lhsType != "VoxObject" && p.value){
                    bool isEmptyLiteral = false;
                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(p.value)){
                        if (dl->keys.empty()) isEmptyLiteral = true;
                    }
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(p.value)){
                        if (ll->items.empty()) isEmptyLiteral = true;
                    }
                    if (!isEmptyLiteral){
                        propagateNullType(p.value, lhsType);

                        checkExprAssignable(p.value, lhsType, p.line);
                    }
                }
            }
            if (n->finalExpr) typeCheckExpr(n->finalExpr);
            return;
        }

        // ??
        if (auto n = std::dynamic_pointer_cast<ListCompNode>(node)){
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            
            for (auto& v : n->vars) {
                if (v.isAssignment) {
                    // List-comp derived binding: Type name = expression.
                    propagateListLiteralType(v.assignValue, v.type);
                    propagateNullType(v.assignValue, v.type);
                    typeCheckExpr(v.assignValue);
                    checkExprAssignable(v.assignValue, v.type, v.line);
                    _typeScopeStack.back()[v.name] = v.type; _accessorScopeStack.back()[v.name] = VarAccessBinding{};
                    continue;
                }
                // ??ForeachNode ?iterable ?
                //   ListLiteralNode / DictLiteralNode?[x] ?List<any>?
                //   ?_current_() ?Any&dd() ?no matching function?
                if (v.iterable) {
                    std::string itemType = v.type;
                    if (!itemType.empty() && itemType.back() == '?') {
                        itemType = itemType.substr(0, itemType.size() - 1);
                    }
                    if (!itemType.empty() && itemType != "?") {
                        propagateListLiteralType(v.iterable, "List<" + itemType + ">");
                    }
                }
                typeCheckExpr(v.iterable);
                _typeScopeStack.back()[v.name] = v.type; _accessorScopeStack.back()[v.name] = VarAccessBinding{};
            }
            
            typeCheckExpr(n->expr);
            
            if (n->condition) {
                typeCheckExpr(n->condition, false, true);
            }
            if (n->whileCond) {
                typeCheckExpr(n->whileCond, false, true);
            }
            
            // ?7621?C++ ?
            n->targetType = "List<" + inferExprType(n->expr) + ">";
            
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // Lambda
        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});

            // ??constraint ?ConstraintSet?
            for (const auto& p : lam->params){
                if (p.constraint.has_value()){
                    for (const auto& c : p.constraint->items){
                        for (const auto& a : c.args){
                            typeCheckExpr(a);
                        }
                    }
                }
            }

            for (const auto& p : lam->params){
                _typeScopeStack.back()[p.name] = p.type; _accessorScopeStack.back()[p.name] = VarAccessBinding{};
                if (p.isConst) _constScopeStack.back().insert(p.name);  // ?
            }
            std::string savedRet = _semCurrentReturnType;
            _semCurrentReturnType = lam->returnType;
            if (lam->body){
                for (const auto& s : lam->body->statements) typeCheckStmt(s);
            }
            _semCurrentReturnType = savedRet;
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }
        
        // ?+ ?
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            // ??weak ?
            std::string varType = lookupVarType(v->name);
            if (varType.rfind("weak ", 0) == 0) {
                v->isWeak = true;
            }

            // ??
            if (v->name == "int" || v->name == "string" || v->name == "bool" || 
                v->name == "char" || v->name == "float" || v->name == "double" || v->name == "any") {
                return;
            }
            
            // ??"vox_g_" ???/ ?
            std::string nm = v->name;
            static const std::string voxPrefix = "vox_g_";
            bool hadPrefix = (nm.size() > voxPrefix.size() &&
                            nm.compare(0, voxPrefix.size(), voxPrefix) == 0);
            if (hadPrefix){
                nm = nm.substr(voxPrefix.size());
            }

            std::string lastSeg = nm;
            auto nsPos = lastSeg.rfind("::");
            if (nsPos != std::string::npos){
                lastSeg = lastSeg.substr(nsPos + 2);
            }
            
            bool known = false;

            for (auto it = _typeScopeStack.rbegin();
                 it != _typeScopeStack.rend(); ++it){
                if (it->count(nm)){
                    known = true;
                    break;
                }
            }

            // ?
            // ?Parser ?Parser 
            // ?_typeScopeStack ?
            if (!known && _parseVarTypes.count(nm) > 0){
                known = true;
            }

            if (!known && _parseVarTypes.count(lastSeg) > 0){
                known = true;
            }
            if (!known && _knownClasses.count(nm))          known = true;
            if (!known && _knownClasses.count(lastSeg))     known = true;
            if (!known && _knownInterfaces.count(nm))       known = true;
            if (!known && _knownInterfaces.count(lastSeg))  known = true;
            if (!known && _knownEnums.count(nm))            known = true;
            if (!known && _knownEnums.count(lastSeg))       known = true;
            if (!known && _knownNamespaces.count(nm))       known = true;
            if (!known && _knownExceptions.count(nm))       known = true;
            // 1. ?extern ?
            if (!known && _functionSignatures.count(nm)) {
                if (_voxFunctionNames.count(nm) > 0 || _externFunctions.count(nm) > 0) {
                    known = true;
                }
            }
            if (!known && _functionSignatures.count(lastSeg)) {
                if (_voxFunctionNames.count(lastSeg) > 0 || _externFunctions.count(lastSeg) > 0) {
                    known = true;
                }
            }
            // ???
            if (!known && _signalSignatures.count(nm))      known = true;
            if (!known && _signalSignatures.count(lastSeg)) known = true;

            // 2. ? using Code; ?
            //    ?
            if (!known) {
                for (const auto& ns : _importAllNs) {
                    if (_namespaceMembers.count(ns) && _namespaceMembers[ns].count(nm)) {
                        known = true;
                        break;
                    }
                }
            }
            if (!known) {
                for (const auto& ns : _importAllNs) {
                    if (_namespaceMembers.count(ns) && _namespaceMembers[ns].count(lastSeg)) {
                        known = true;
                        break;
                    }
                }
            }
            // ?from X using a, b; ?
            if (!known && isFromImportedName(nm)) known = true;
            if (!known && lastSeg != nm && isFromImportedName(lastSeg)) known = true;
            if (!known && _functionSignatures.count(lastSeg)) known = true;
            // Code using Code;` ??
            // ?Code e ?
            // ?chunk ?namespace ?
            if (!known && _userImportedCode) {
                for (const auto& kv : _functionSignatures) {
                    const std::string& fullName = kv.first;
                    if (fullName.size() > nm.size() + 2 &&
                        fullName.compare(fullName.size() - nm.size(), nm.size(), nm) == 0 &&
                        fullName.rfind("vox_mod_Code::", 0) == 0) {
                        known = true;
                        v->name = "vox_mod_Code::" + nm;
                        break;
                    }
                }
            }
            if (!known && _templateParams.count(nm))        known = true;
            if (!known && _templateParams.count(lastSeg))   known = true;
            if (!known && _globalVarNames.count(nm))        known = true;
            if (!known && _globalVarNames.count(lastSeg))   known = true;
            // ??`using X.*` ?const/?
            //   .v ?MOUSE_LEFT ?window/_init_.v_mod_Code_window?
            if (!known){
                auto ownerIt = _moduleVarOwners.find(nm);
                if (ownerIt == _moduleVarOwners.end() && lastSeg != nm){
                    ownerIt = _moduleVarOwners.find(lastSeg);
                }
                if (ownerIt != _moduleVarOwners.end()){
                    for (const auto& ownerNs : ownerIt->second){
                        if (isImportAllForNs(ownerNs) ||
                            isFromImportedName(nm, ownerNs) ||
                            (lastSeg != nm && isFromImportedName(lastSeg, ownerNs))){
                            known = true;
                            break;
                        }
                    }
                }
            }
            // ?1?
            if (!known && !_currentClassName.empty() &&
                _classSignals.count(_currentClassName) > 0 &&
                _classSignals[_currentClassName].count(nm) > 0){
                known = true;
            }
            if (!known){
                // ??
                std::string suggestion;
                for (const auto& kv : _functionSignatures) {
                    const std::string& fullName = kv.first;
                    if (fullName.size() > nm.size() + 2 &&
                        fullName.compare(fullName.size() - nm.size(), nm.size(), nm) == 0 &&
                        fullName[fullName.size() - nm.size() - 2] == ':' &&
                        fullName[fullName.size() - nm.size() - 1] == ':')
                    {
                        std::string ns = fullName.substr(0, fullName.size() - nm.size() - 2);
                        // ?
                        for (const auto& alias : _namespaceAliases) {
                            if (alias.second == ns) {
                                suggestion = alias.first + "." + nm;
                                break;
                            }
                        }
                        if (!suggestion.empty()) break;
                    }
                }

                std::string msg = "'" + nm + "' is not defined";
                if (!suggestion.empty()) {
                    msg += "\n  (hint: did you mean '" + suggestion + "'?)";
                }
                int len = nm.empty() ? 1 : (int)nm.size();
                throw CompileError(EX_NAME, msg, _fileName, getLine(v->line), v->line, v->col, len, "");
            }
            _varUsed.insert(nm);   // ??_varDeclLine ?
            
            // ????
            //   ?Parser 1 namespace7?vox_g_ ?
            if (!hadPrefix && _isTopLevel && _nsDepth == 0){
                bool isLocal = false;
                for (std::size_t i = 1; i < _typeScopeStack.size(); ++i){
                    if (_typeScopeStack[i].count(nm)){ isLocal = true; break; }
                }
                // ??
                bool isTopLevelVar = !_typeScopeStack.empty()
                                   && _typeScopeStack[0].count(nm) > 0;
                if (!isLocal && isTopLevelVar && _globalVarNames.count(nm) > 0){
                    v->name = "vox_g_" + nm;
                }
            }

            // Variable read/write accessors.
            {
                VarAccessBinding accBinding;
                if (lookupAccessorBinding(nm, accBinding) && accBinding.spec) {
                    const auto& sp = accBinding.spec;
                    const bool isRaw = (v->isAddressTarget) ||
                                       (_activeAccessorSpec && sp == _activeAccessorSpec &&
                                       _activeAccessorVar == nm && !_activeAccessorVar.empty());
                    if (isRaw) {
                        v->accessorRaw = true;
                    } else if (v->isAssignmentTarget) {
                        if (!sp->write) {
                            throwAtPos(EX_NAME,
                                "variable '" + nm + "' is read-only: cannot assign to it",
                                v->line, v->col, (int)nm.size());
                        }
                        v->accessor = sp;
                        v->accessorIsField = accBinding.isField;
                        v->accessorIsStatic = accBinding.isStatic;
                        v->accessorOwnerClass = accBinding.ownerClass;
                    } else {
                        if (!sp->read) {
                            throwAtPos(EX_NAME,
                                "variable '" + nm + "' is write-only: cannot read it",
                                v->line, v->col, (int)nm.size());
                        }
                        if (sp->readBody) {
                            v->accessor = sp;
                            v->accessorIsField = accBinding.isField;
                            v->accessorIsStatic = accBinding.isStatic;
                            v->accessorUseGetter = true;
                            v->accessorOwnerClass = accBinding.ownerClass;
                        }
                    }
                }
            }

            // ??foreach ?optional ?bool 71S1?
            //   ?_optionalLoopVarseCheck ?set ?
            if (inBoolContext && v->isOptionalLoopVar){
                v->forceNoDeref = true;
            }

            return;
        }

        // ?
        if (auto n = std::dynamic_pointer_cast<CallNode>(node)){
            // `self` in an argument position means the shared owner (e.g.
            // bullets.add(self), bullets.remove(self)), not raw (*this).
            for (auto& arg : n->args) {
                if (auto sn = std::dynamic_pointer_cast<SelfNode>(arg)) {
                    std::string cls = sn->isAppendSelf ? _currentAppendHostClass : _currentClassName;
                    if (!cls.empty() && vox_is_shared_owned(cls))
                        arg = std::make_shared<SelfSharedNode>(sn->isAppendSelf);
                } else if (std::dynamic_pointer_cast<OtherNode>(arg) && _inAppendContext) {
                    if (vox_is_shared_owned(_currentAppendHostClass))
                        arg = std::make_shared<SelfSharedNode>(true);
                }
            }
            // Mark direct `ref` arguments; any other `ref expr` is a Point address expression.
            for (auto& arg : n->args) {
                if (auto r = std::dynamic_pointer_cast<RefArgNode>(arg)) r->isCallArgument = true;
                else if (auto na = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                    if (auto r = std::dynamic_pointer_cast<RefArgNode>(na->value)) r->isCallArgument = true;
                }
            }

            // Point<T> built-in methods (mapped to inline vox::Point<T>).
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                std::string recvType = inferExprType(m->object);
                if (isPointTypeName(recvType)) {
                    typeCheckExpr(m->object);
                    for (const auto& a : n->args) typeCheckExpr(a);
                    std::string elemType = pointElementType(recvType);
                    const std::string shown = displayTypeName(recvType);
                    auto arityError = [&](const std::string& expect) {
                        throwAtPos(EX_ARGUMENT,
                            "'" + shown + "." + m->member + "()' expects " + expect
                            + " argument(s), but " + std::to_string(n->args.size()) + " given",
                            n->line, m->col, (int)m->member.size());
                    };
                    if (m->member == "get" || m->member == "getAddress" || m->member == "isNull") {
                        if (!n->args.empty()) arityError("0");
                        return;
                    }
                    if (m->member == "set") {
                        if (n->args.size() != 1) arityError("1");
                        std::string actual = inferExprType(n->args[0]);
                        if (actual != "?" && actual != "any" &&
                            !typeCompatible(actual, elemType)) {
                            throwAtPos(EX_TYPE,
                                "Point<" + elemType + ">.set() expects a value of type '" + elemType
                                + "', not '" + displayTypeName(actual) + "'",
                                n->line, m->col, (int)m->member.size());
                        }
                        return;
                    }
                    throwAtPos(EX_NAME,
                        "'" + shown + "' has no method named '" + m->member + "'",
                        m->line, m->col, (int)m->member.size());
                }
            }

            // ?SS?async Task ?then / get / ready ?
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                if (m->member == "then" || m->member == "get" || m->member == "ready") {
                    typeCheckExpr(n->callee); 
                    for (const auto& a : n->args) typeCheckExpr(a);
                    return; // ?
                }
            }

            // ??onChange / removeChange / offChange / clearChange
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                if (m->member == "onChange" ||
                    m->member == "removeChange" ||
                    m->member == "offChange" ||
                    m->member == "clearChange") {
                    // ?X111?callee13?n ?vox_g_n?
                    typeCheckExpr(n->callee); 
                    
                    // ??
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)) {
                        std::string varType = lookupVarType(v->name);
                        if (varType.rfind("Reactive<", 0) == 0) {
                            std::string inner = varType.substr(9, varType.size() - 10);
                            
                            // ???
                            while (!inner.empty() && inner.back() == '?') inner.pop_back();
                            
                            std::string innerCls = lastTypeSegment(inner);
                            
                            // ??
                            std::string curCls = innerCls;
                            while (!curCls.empty()) {
                                if (_classMembers.count(curCls) && _classMembers[curCls].count("onChange")) {
                                    // ? vox_g_ ?
                                    std::string displayName = v->name;
                                    static const std::string voxPrefix = "vox_g_";
                                    if (displayName.size() > voxPrefix.size() && 
                                        displayName.compare(0, voxPrefix.size(), voxPrefix) == 0) {
                                        displayName = displayName.substr(voxPrefix.size());
                                    }
                                    
                                    throwAtLine(EX_TYPE, 
                                        "ambiguous 'onChange' on '" + displayName + 
                                        "': class '" + curCls + "' defines 'onChange'. "
                                        "Please rename the class method to avoid conflict with Reactive.", 
                                        n->line);
                                }
                                auto it = _classBaseMap.find(curCls);
                                if (it != _classBaseMap.end()) {
                                    curCls = lastTypeSegment(it->second);
                                } else {
                                    curCls = "";
                                }
                            }
                        }
                    }
                    
                    for (const auto& a : n->args) typeCheckExpr(a);
                    return; // ?
                }
            }
            // ============================================================
            // ??List emove / indexOf / contains
            //   ?C++?
            // ============================================================
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                checkConstMethodCall(*n);
                checkContainerMethodCall(*n, *m);
            }

            // window.draw.text ?string?
            // Draw::text(Window, Dict<...>, ...) ?C++ ?
            {
                auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee);
                if (m && m->member == "text" && n->args.size() >= 2){
                    std::string objT = inferExprType(m->object);
                    std::string base = lastTypeSegment(objT);
                    auto dot = base.rfind('.');
                    if (dot != std::string::npos) base = base.substr(dot + 1);
                    if (base == "Draw"){
                        std::string actual = inferExprType(n->args[1]);
                        if (!actual.empty() && actual != "any" && !isAssignable(actual, "string")){
                            throwAtLine(EX_TYPE,
                                "draw.text() argument 2 must be 'string', got '" +
                                displayTypeName(actual) + "' ?index the dictionary first, "
                                "e.g. I18N[lang[\"language\"]][\"key\"]  ^^",
                                n->line);
                        }
                    }
                }
            }

            // RGB Colors.WHITE ?Color?RGB ?
            // RGB(Color)++  Vox ?
            {
                auto shortTypeName = [](std::string t){
                    auto p = t.rfind("::");
                    if (p != std::string::npos) t = t.substr(p + 2);
                    p = t.rfind('.');
                    if (p != std::string::npos) t = t.substr(p + 1);
                    return t;
                };
                std::string calleeName = callCalleeName(n->callee);
                if (shortTypeName(calleeName) == "RGB" && n->args.size() == 1){
                    std::string actual = inferExprType(n->args[0]);
                    if (actual == "?" && n->args[0]->toString().find("Colors.") != std::string::npos)
                        actual = "Color";
                    if (shortTypeName(actual) == "Color"){
                        std::string srcLine = getLine(n->line);
                        int ccol = (int)srcLine.find("RGB");
                        if (ccol == (int)std::string::npos) ccol = 0;
                        throwAtPos(EX_TYPE,
                            "RGB() expects 3 ints or a tuple<int,int,int>, got Color. "
                            "Colors.WHITE is already a Color; use window.Colors.WHITE directly "
                            "or window.RGB(255,255,255). ^^",
                            n->line, ccol, 3);
                    }
                }
            }

            // ============================================================
            // A. ?heal(...) ??Append ?selfer?
            // ============================================================
            if (_inAppendContext && !_currentAppendHostClass.empty()){
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)){
                    // ?
                    bool isLocal = false;
                    for (std::size_t i = 1; i < _typeScopeStack.size(); ++i){
                        if (_typeScopeStack[i].count(v->name)){ isLocal = true; break; }
                    }
                    if (!isLocal &&
                        _appendMethods.count(_currentAppendHostClass) &&
                        _appendMethods[_currentAppendHostClass].count(v->name)){
                        n->isAppendCall = true;
                        n->appendOwnerClass = _currentAppendHostClass;
                        n->appendMethodName = v->name;

                        for (const auto& a : n->args) typeCheckExpr(a);

                        const auto& sigs = _appendMethods[_currentAppendHostClass][v->name];
                        bool ok = false;
                        for (const auto& sig : sigs){
                            if (sig.size() != n->args.size()) continue;
                            bool sigOk = true;
                            for (std::size_t i = 0; i < sig.size(); ++i){
                                if (!isAssignable(inferExprType(n->args[i]), sig[i].type)){
                                    sigOk = false; break;
                                }
                            }
                            if (sigOk){ ok = true; break; }
                        }
                        if (!ok){
                            throwAtLine(EX_ARGUMENT,
                                "append method '" + _currentAppendHostClass + "." + v->name +
                                "()' argument list does not match any overload",
                                n->line);
                        }
                        return;
                    }
                }
            }

            // ============================================================
            // B. self.heal(...) / player.heal(...) ??append ?
            //    other.heal(...) ?
            // ============================================================
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                // SS?reactive ?.onChange / removeChange / offChange / clearChange
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                    if (m->member == "onChange" ||
                        m->member == "removeChange" ||
                        m->member == "offChange" ||
                        m->member == "clearChange") {
                        // ?
                        for (const auto& a : n->args) typeCheckExpr(a);
                        return; // ?
                    }
                }

                bool isOtherReceiver =
                    std::dynamic_pointer_cast<OtherNode>(m->object) != nullptr;

                if (!isOtherReceiver){
                    std::string cls = inferReceiverClass(m->object);
                    // ??Append ?
                    if (cls.empty() && _inAppendContext && std::dynamic_pointer_cast<SelfNode>(m->object)) {
                        cls = _currentAppendHostClass;
                    }

                    if (!cls.empty() &&
                        _appendMethods.count(cls) &&
                        _appendMethods[cls].count(m->member)){
                        
                        n->isAppendCall = true;
                        n->appendOwnerClass = cls;
                        n->appendMethodName = m->member;

                        typeCheckExpr(m->object);   // ?self / player ?typeCheck
                        for (const auto& a : n->args) typeCheckExpr(a);

                        const auto& sigs = _appendMethods[cls][m->member];
                        bool ok = false;
                        for (const auto& sig : sigs){
                            if (sig.size() != n->args.size()) continue;
                            bool sigOk = true;
                            for (std::size_t i = 0; i < sig.size(); ++i){
                                if (!isAssignable(inferExprType(n->args[i]), sig[i].type)){
                                    sigOk = false; break;
                                }
                            }
                            if (sigOk){ ok = true; break; }
                        }
                        if (!ok){
                            throwAtLine(EX_ARGUMENT,
                                "append method '" + cls + "." + m->member +
                                "()' argument list does not match any overload",
                                n->line);
                        }
                        return;
                    }
                }
            }

            // ============================================================
            // C. ?CallNode ?
            // ============================================================
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                std::string fnType;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)) {
                    std::string objT = lookupVarType(v->name);
                    std::string cls = lastTypeSegment(objT);
                    auto fit = _classFieldTypes.find(cls);
                    if (fit != _classFieldTypes.end() && fit->second.count(m->member)) {
                        fnType = fit->second[m->member];
                    }
                } else if (std::dynamic_pointer_cast<SelfNode>(m->object)) {
                    auto fit = _classFieldTypes.find(_currentClassName);
                    if (fit != _classFieldTypes.end() && fit->second.count(m->member)) {
                        fnType = fit->second[m->member];
                    }
                }
                // 7811?"(" ?")"?(?void(string, any))
                if (!fnType.empty() && fnType.find("(") != std::string::npos) {
                    n->isClosureCall = true;
                }
            } else if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)) {
                // ??lambda ??
                //   ?bool(int) pressed = ...; ?(pressed ? pressed(...) : (void)0)
                std::string vt = lookupVarType(v->name);
                if (!vt.empty() && vt.find("(") != std::string::npos
                    && !vt.empty() && vt.back() == '?') {
                    n->isClosureCall = true;
                }
            }


            if (n->isAppendCall){
                // ?typeCheck
                for (const auto& a : n->args) typeCheckExpr(a);

                // ?other?
                const auto& sigs = _appendMethods[n->appendOwnerClass][n->appendMethodName];
                bool ok = false;
                for (const auto& sig : sigs){
                    if (sig.size() != n->args.size()) continue;
                    bool sigOk = true;
                    for (std::size_t i = 0; i < sig.size(); ++i){
                        std::string actual = inferExprType(n->args[i]);
                        if (!isAssignable(actual, sig[i].type)){
                            sigOk = false; break;
                        }
                    }
                    if (sigOk){ ok = true; break; }
                }
                if (!ok){
                    throwAtLine(EX_ARGUMENT,
                          "append method '" + n->appendOwnerClass + "." +
                          n->appendMethodName +
                          "()' argument list does not match any overload",
                          n->line);
                }
                return;
            }

            // ???
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)) {
                std::string varType = lookupVarType(v->name);
                if (varType != "?" && varType != "any") {
                    std::string ret;
                    std::vector<std::string> params;
                    if (splitFunctionType(varType, ret, params)) {
                        if (params.size() != n->args.size()) {
                            throwAtLine(EX_ARGUMENT,
                                "function variable '" + v->name + "' expects " +
                                std::to_string(params.size()) + " argument(s), got " +
                                std::to_string(n->args.size()) + " ^^",
                                n->line);
                        }
                        for (std::size_t ai = 0; ai < n->args.size(); ++ai) {
                            std::string actual = inferExprType(n->args[ai]);
                            if (!isAssignable(actual, params[ai])) {
                                throwAtLine(EX_ARGUMENT,
                                    "argument " + std::to_string(ai + 1) + " of '" + v->name +
                                    "' expects '" + params[ai] + "', got '" + actual + "'",
                                    n->line);
                            }
                        }
                    } else {
                        std::string callCls = lastTypeSegment(varType);
                        while (!callCls.empty() && (callCls.back() == '?' || callCls.back() == '&'))
                            callCls.pop_back();
                        auto callDot = callCls.rfind('.');
                        if (callDot != std::string::npos) callCls = callCls.substr(callDot + 1);
                        if (_knownClasses.count(callCls)) {
                            checkClassCallInvocation(*n, *v, varType);
                        } else if (!_knownClasses.count(varType)) {
                            throwAtLine(EX_TYPE, 
                                  "cannot call variable '" + v->name + "' of non-function type '" + varType + "'  ||~^_^~||", 
                                  n->line);
                        }
                    }
                }
            }

            // ?11??
            for (const auto& a : n->args){
                typeCheckExpr(a);
            }

            // ??CastNode?optional ?optional ??
            {
                std::function<void(const AstNodePtr&)> forceKeepOpt = [&](const AstNodePtr& node) {
                    if (!node) return;
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)) {
                        if (v->isOptionalLoopVar) v->forceNoDeref = true;
                    } else if (auto c = std::dynamic_pointer_cast<CastNode>(node)) {
                        forceKeepOpt(c->expr);
                    } else if (auto r = std::dynamic_pointer_cast<RefArgNode>(node)) {
                        forceKeepOpt(r->target);
                    }
                };
                for (const auto& a : n->args) {
                    forceKeepOpt(a);
                }
            }

            // ??resolveCallParams??
            resolveCallParams(*n);
            
            // ?olveCallParams ?NamedArgNode
            for (const auto& a : n->args){
                if (auto na = std::dynamic_pointer_cast<NamedArgNode>(a)){
                    std::string fnName = callCalleeName(n->callee);
                    const std::string shownFnName = displayCallName(fnName);
                    throwAtLine(EX_ARGUMENT,
                        "named argument '" + na->name + "' in '" + shownFnName
                        + "(...)' cannot be matched ?function signature unknown or parameter name is wrong",
                        n->line);
                }
            }

            // ??
            //   ?int(int)?func ?
            if (!n->templateArgs.empty()){
                std::string calleeName = callCalleeName(n->callee);
                std::string lookupName = calleeName;

                auto dotPos = lookupName.rfind('.');
                if (dotPos != std::string::npos){
                    lookupName = lookupName.substr(dotPos + 1);
                }

                auto colonPos = lookupName.rfind("::");
                if (colonPos != std::string::npos){
                    lookupName = lookupName.substr(colonPos + 2);
                }

                if (_genericFunctions.count(calleeName) == 0 &&
                    _genericFunctions.count(lookupName) == 0){
                    n->templateArgs.clear();
                }
            }

            // ??any ?foreach ?optional ?optional ?
            {
                std::string fnName = callCalleeName(n->callee);
                const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(fnName);
                if (sigsPtr && !sigsPtr->empty()) {
                    for (const auto& sig : *sigsPtr) {
                        for (std::size_t i = 0; i < n->args.size(); ++i) {
                            bool isAny = false;
                            if (i < sig.size()) {
                                if (sig[i].type == "any" || sig[i].isVariadic) isAny = true;
                            } else if (!sig.empty() && sig.back().isVariadic) {
                                isAny = true;
                            }
                            if (isAny) {
                                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->args[i])) {
                                    if (v->isOptionalLoopVar) {
                                        v->forceNoDeref = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ??targetType ?
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string objType = inferExprType(m->object);
                std::string normalized = normalizeBuiltinType(objType);
                auto typeArgs = extractTypeArgs(objType);

                if (normalized == "List" && typeArgs.size() >= 1){
                    const std::string& elemType = typeArgs[0];
                    if (m->member == "add" && n->args.size() == 1){
                        propagateListLiteralType(n->args[0], elemType);
                    } else if (m->member == "insert" && n->args.size() == 2){
                        propagateListLiteralType(n->args[1], elemType);
                    }
                } else if (normalized == "Dict" && typeArgs.size() >= 2){
                    const std::string& kType = typeArgs[0];
                    const std::string& vType = typeArgs[1];
                    if (m->member == "add" && n->args.size() == 2){
                        propagateListLiteralType(n->args[0], kType);
                        propagateListLiteralType(n->args[1], vType);
                    } else if (m->member == "get" && n->args.size() == 2){
                        propagateListLiteralType(n->args[1], vType);
                    }
                }
            }

            // X111?callee?inferReceiverClass 041117?
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                typeCheckExpr(m, /*asCallee=*/true);
            } else {
                typeCheckExpr(n->callee);
            }

            // A literal / value expression is not callable unless it is a
            // function-typed value, an `any` dynamic call, or class-like
            // (instance `_call_`). Reject e.g. `"123"(10)` in Vox rather than
            // emitting C++ `"123"(10)` which g++ reports as a C++ error.
            if (!std::dynamic_pointer_cast<MemberAccessNode>(n->callee) &&
                !std::dynamic_pointer_cast<VariableNode>(n->callee)) {
                std::string calleeType = inferExprType(n->callee);
                std::string shortCalleeClass = magicShortClass(calleeType);
                bool isFunctionValue = calleeType.find('(') != std::string::npos;
                bool isDynamicCall = calleeType.empty() || calleeType == "?" ||
                                     calleeType == "any";
                bool isClassLike = !shortCalleeClass.empty() &&
                    (_knownClasses.count(shortCalleeClass) > 0 ||
                     _knownInterfaces.count(shortCalleeClass) > 0);
                if (!isFunctionValue && !isDynamicCall && !isClassLike) {
                    int cc = (n->col > 0 ? n->col : 1);
                    throwAtPos(EX_TYPE,
                        "expression of type '" + displayTypeName(calleeType) +
                        "' is not callable",
                        n->line, cc, 1);
                }
            }

            // ??
            if (!n->isSignalCall){
                // haracter.e() / self.e()
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                    std::string cls = inferReceiverClass(m->object);
                    if (!cls.empty() &&
                        _classSignals.count(cls) > 0 &&
                        _classSignals[cls].count(m->member) > 0){
                        n->isSignalCall = true;
                    }
                }
                // ollision()?
                if (!n->isSignalCall){
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)){
                        if (!_currentClassName.empty() &&
                            _classSignals.count(_currentClassName) > 0 &&
                            _classSignals[_currentClassName].count(v->name) > 0){
                            n->isSignalCall = true;
                        }
                    }
                }
            }

            // ??+ ?return
            if (n->isSignalCall){
                std::vector<Param> sigParams;
                bool found = false;

                // ?A?/ ariableNode callee?
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)){
                    auto sit = _signalSignatures.find(v->name);
                    if (sit != _signalSignatures.end()){
                        sigParams = sit->second;
                        found = true;
                    }
                    if (!found && !_currentClassName.empty() &&
                        _classSignalParams.count(_currentClassName) > 0 &&
                        _classSignalParams[_currentClassName].count(v->name) > 0){
                        sigParams = _classSignalParams[_currentClassName][v->name];
                        found = true;
                    }
                }
                // ?BmberAccessNode callee?
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                    std::string cls = inferReceiverClass(m->object);
                    if (!cls.empty() &&
                        _classSignalParams.count(cls) > 0 &&
                        _classSignalParams[cls].count(m->member) > 0){
                        sigParams = _classSignalParams[cls][m->member];
                        found = true;
                    }
                }

                if (found){
                    if (sigParams.size() != n->args.size()){
                        throwAtLine(EX_ARGUMENT,
                              "signal expects "
                              + std::to_string(sigParams.size())
                              + " argument(s), but "
                              + std::to_string(n->args.size()) + " given",
                              n->line);
                    }
                    for (std::size_t i = 0; i < sigParams.size(); ++i){
                        std::string actual = inferExprType(n->args[i]);
                        if (!typeCompatible(actual, sigParams[i].type)){
                            throwAtLine(EX_TYPE,
                                  "signal argument " + std::to_string(i + 1)
                                  + " must be '" + sigParams[i].type
                                  + "', not '" + actual + "' :(",
                                  n->line);
                        }
                    }
                }
                return;
            }

            // ??tuple ?
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string objType = inferExprType(m->object);
                if (objType.rfind("tuple<", 0) == 0) {
                    if (m->member == "size") {
                        if (n->args.size() != 0) {
                            throwAtLine(EX_ARGUMENT, "'tuple.size()' expects 0 argument(s), but " + std::to_string(n->args.size()) + " given", n->line);
                        }
                        n->isTupleSizeCall = true;
                        return;
                    } else if (m->member == "toString") {
                        if (n->args.size() != 0) {
                            throwAtLine(EX_ARGUMENT, "'tuple.toString()' expects 0 argument(s), but " + std::to_string(n->args.size()) + " given", n->line);
                        }
                        n->callee = std::make_shared<VariableNode>("vox::vox_str"); 
                        n->args = { m->object };
                        return;
                    } else {
                        throwAtLine(EX_NAME, "'tuple' has no method named '" + m->member + "'", n->line);
                    }
                }
            }

            // ??
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string objType = inferExprType(m->object);
                std::string normalized = normalizeBuiltinType(objType);
                if (!normalized.empty()){
                    const auto& table = builtinMethodTable();
                    auto typeIt = table.find(normalized);
                    if (typeIt != table.end()){
                        auto methIt = typeIt->second.find(m->member);
                        if (methIt != typeIt->second.end()){
                            int argc = (int)n->args.size();
                            const auto& sig = methIt->second;
                            bool ok = (argc >= sig.minArgs)
                                   && (sig.maxArgs < 0 || argc <= sig.maxArgs);
                            if (!ok){
                                std::string expect;
                                if (sig.minArgs == sig.maxArgs){
                                    expect = std::to_string(sig.minArgs);
                                } else if (sig.maxArgs < 0){
                                    expect = "at least " + std::to_string(sig.minArgs);
                                } else {
                                    expect = std::to_string(sig.minArgs)
                                           + " to " + std::to_string(sig.maxArgs);
                                }
                                throwAtLine(EX_ARGUMENT,
                                    "'" + normalized + "." + m->member + "()' "
                                    "expects " + expect + " argument(s), but "
                                    + std::to_string(argc) + " given",
                                    n->line);
                            }
                        } else {
                            // ???1?
                            if (normalized == "any") {
                                throwAtLine(EX_NAME,
                                    "'any' has no method named '" + m->member + "'.\n"
                                    "  (hint: 'any' uses explicit runtime reflection; direct method syntax is checked statically.\n"
                                    "   Call it dynamically with: p.call(\"" + m->member + "\", args...);\n"
                                    "   Or read/write fields with p.read(\"field\") / p.write(\"field\", value); or use an interface.)",
                                    n->line);
                            } else {
                                std::string msg = (normalized == "any")
                                    ? "'any' has no method named '" + m->member + "'.\n  (hint: ...)"
                                    : "'" + normalized + "' has no method named '" + m->member + "'";
                                throwAtPos(EX_NAME, msg, n->line, m->col, 1);
                            }
                        }
                        return;   // ?
                    }
                }
            }

            // ??
            {
                std::string name = callCalleeName(n->callee);
                if (!name.empty()) {
                    const auto* sigsPtr = findSignatureList(name);
                    if (sigsPtr && !sigsPtr->empty()) {
                        const auto& params = (*sigsPtr)[0];
                        for (std::size_t i = 0; i < n->args.size() && i < params.size(); ++i) {
                            std::string actual = inferExprType(n->args[i]);
                            std::string expected = params[i].type;

                            // 1. char <- string
                            if (expected == "char" && actual == "string") {
                                n->args[i] = std::make_shared<CastNode>("char", n->args[i], nullptr, n->line);
                            }
                            // 2. ?any -> int / string / float ?
                            else if (actual == "any" && expected != "any" && expected != "?") {
                                if (isIntegerType(expected) || expected == "float" || expected == "double" || expected == "string" || expected == "bool" || expected == "char") {
                                    n->args[i] = std::make_shared<CastNode>(expected, n->args[i], nullptr, n->line);
                                }
                            }
                        }
                    }
                }
            }

            // ?
            processVariadicCalls(*n);
            checkCallArgs(*n);
            checkCallArgCount(*n);
            return;
        }
        

        // ???target
        if (auto n = std::dynamic_pointer_cast<PostIncrementNode>(node)){
            auto vn = std::dynamic_pointer_cast<VariableNode>(n->target);
            auto ma = std::dynamic_pointer_cast<MemberAccessNode>(n->target);
            if (vn) vn->isAssignmentTarget = true;
            if (ma) ma->isAssignmentTarget = true;
            typeCheckExpr(n->target);
            if (vn) {
                if (vn->accessor && !vn->accessorRaw && !vn->accessor->read) {
                    throwAtPos(EX_NAME,
                        "variable '" + vn->name + "' is write-only: cannot read it in an increment",
                        vn->line, vn->col, (int)vn->name.size());
                }
                vn->isAssignmentTarget = false;
            }
            if (ma) {
                if (ma->accessor && !ma->accessorRaw && !ma->accessor->read) {
                    throwAtPos(EX_NAME,
                        "field '" + ma->member + "' is write-only: cannot read it in an increment",
                        ma->line, ma->col, (int)ma->member.size());
                }
                ma->isAssignmentTarget = false;
            }
            checkConstTarget(n->target, n->line);   // ?

            // For class values, lower postfix x++ / x-- to the same
            // _add_/_sub_ operators used by + / -, constructing a one-valued
            // RHS of the same class: old = x; x = x +/- Class(1); return old.
            std::string incType = inferExprType(n->target);
            std::string incCls = magicShortClass(incType);
            if (!incCls.empty() && _knownClasses.count(incCls) > 0) {
                const std::string wantMagic = n->isDecrement ? "_sub_" : "_add_";
                int opCol = n->col > 0 ? n->col : 1;
                if (!classHasMagic(incCls, wantMagic.c_str())) {
                    throwAtPos(EX_TYPE,
                        "class '" + displayTypeName(incType) + "' does not define '" +
                        wantMagic + "()'; cannot apply postfix '" +
                        (n->isDecrement ? "--" : "++") + "'",
                        n->line, opCol, 2);
                }
                bool canMakeOne = false;
                if (const auto* ctors = findSignatureList(incType)) {
                    for (const auto& sig : *ctors) {
                        if (sig.size() == 1 && !sig[0].isVariadic &&
                            isAssignable("int", sig[0].type)) {
                            canMakeOne = true;
                            break;
                        }
                    }
                }
                if (!canMakeOne) {
                    auto nit = _classNewTargetType.find(incCls);
                    if (nit != _classNewTargetType.end()) {
                        for (const auto& targetType : nit->second) {
                            if (isAssignable("int", targetType)) {
                                canMakeOne = true;
                                break;
                            }
                        }
                    }
                }
                if (!canMakeOne) {
                    throwAtPos(EX_TYPE,
                        "postfix '" + std::string(n->isDecrement ? "--" : "++") +
                        "' on class '" + displayTypeName(incType) +
                        "' requires a one-argument constructor accepting 'int'",
                        n->line, opCol, 2);
                }
                if (vox_is_shared_owned(incCls)) {
                    throwAtPos(EX_TYPE,
                        "postfix '" + std::string(n->isDecrement ? "--" : "++") +
                        "' on shared-owned class '" + displayTypeName(incType) +
                        "' is not supported",
                        n->line, opCol, 2);
                }
                n->classIncrementType = incType;
            }
            return;
        }

        if (auto n = std::dynamic_pointer_cast<TernaryNode>(node)){
            typeCheckExpr(n->condition, false, true);   // ?
            typeCheckExpr(n->thenExpr,  false, false);
            typeCheckExpr(n->elseExpr,  false, false);

            // if/else  bool ?string ?
            std::string tt = inferExprType(n->thenExpr);
            std::string et = inferExprType(n->elseExpr);
            if (!tt.empty() && !et.empty() && tt != "?" && et != "?" &&
                !typeCompatible(tt, et) && !typeCompatible(et, tt)) {
                throw CompileError(EX_TYPE,
                    "ternary branches must have compatible types, got '" +
                    displayTypeName(tt) + "' and '" + displayTypeName(et) + "'",
                    _fileName, getLine(n->srcLine >= 0 ? n->srcLine : 1),
                    n->srcLine >= 0 ? n->srcLine : 1,
                    n->srcCol >= 0 ? n->srcCol : 0,
                    n->srcLen > 0 ? n->srcLen : 1, "type mismatch");
            }
            return;
        }

        // ?NullCoalesceNode ?
        if (auto n = std::dynamic_pointer_cast<NullCoalesceNode>(node)){
            typeCheckExpr(n->left);
            typeCheckExpr(n->right);
            
            std::string lt = inferExprType(n->left);
            std::string rt = inferExprType(n->right);
            
            // ?
            // ?C++ ?std::common_type ?
            return;
        }

        // ?
        if (auto n = std::dynamic_pointer_cast<UnaryNode>(node)){
            // ?!x1??bool ?
            typeCheckExpr(n->operand, false, n->op == TokenType::Bang);
            if (n->op == TokenType::Sub && inferExprType(n->operand) == "any"){
                n->useAnyOps = true;
            }
            return;
        }

        // ?+ Any ?
        if (auto n = std::dynamic_pointer_cast<BinaryNode>(node)){
            bool isLogic = (n->op == TokenType::AmpAmp ||
                            n->op == TokenType::PipePipe);
            typeCheckExpr(n->left,  false, isLogic);
            typeCheckExpr(n->right, false, isLogic);
            checkConstantDivByZero(*n);

            std::string lt = inferExprType(n->left);
            std::string rt = inferExprType(n->right);

            // ??
            std::string baseLt = lt;
            if (!baseLt.empty() && baseLt.back() == '?') baseLt.pop_back();
            std::string baseRt = rt;
            if (!baseRt.empty() && baseRt.back() == '?') baseRt.pop_back();

            // ??optional ?C++ ??
            if (!lt.empty() && lt.back() == '?' && n->op != TokenType::EqualEqual && n->op != TokenType::NotEqual) {
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->left)) {
                    v->needsDeref = true;
                    v->forceNoDeref = false;  // ?
                }
            }
            if (!rt.empty() && rt.back() == '?' && n->op != TokenType::EqualEqual && n->op != TokenType::NotEqual) {
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->right)) {
                    v->needsDeref = true;
                    v->forceNoDeref = false;
                }
            }

            // ??isStringConcat ?string ?string? ?
            if (n->op == TokenType::Plus){
                if (baseLt == "string" || baseRt == "string"){
                    n->isStringConcat = true;
                }
            }
            
            // ??any ??
            if (lt == "any" || rt == "any"){
                switch (n->op){
                case TokenType::Plus:
                case TokenType::Sub:
                case TokenType::Mul:
                case TokenType::Div:
                case TokenType::Mod:
                    n->useAnyOps = true;
                    break;
                default:
                    break;
                }
            }
            return;
        }

        // ?
        if (auto n = std::dynamic_pointer_cast<IndexNode>(node)){
            typeCheckExpr(n->object);
            typeCheckExpr(n->index);
            checkConstantIndexOutOfRange(*n);

            std::string objType = inferExprType(n->object);
            // Dict  key key 
            {
                std::string idxT = inferExprType(n->index);
                bool idxIsDict = idxT.rfind("Dict<", 0) == 0 || idxT.rfind("FinalDict<", 0) == 0;
                if (idxIsDict && (objType.rfind("Dict<", 0) == 0 || objType.rfind("FinalDict<", 0) == 0)) {
                    auto kp = extractTypeArgs(objType);
                    if (kp.size() == 2 && !typeCompatible(idxT, kp[0])) {
                        int ccol = n->indexCol > 0 ? n->indexCol : n->col;
                        int clen = n->indexLen > 0 ? n->indexLen : 1;
                        throwAtPos(EX_TYPE,
                            "dict key must be '" + kp[0] + "', not '" + displayTypeName(idxT) + "'",
                            n->line, ccol, clen);
                    }
                }
            }

            // ??Dict ?List ???
            if (objType.rfind("tuple<", 0) == 0) {
                n->isTupleIndex = true;

                if (auto num = std::dynamic_pointer_cast<NumberNode>(n->index)) {
                    n->tupleIndex = static_cast<int>(num->value);
                } else {
                    const std::string msg =
                        "tuple index must be a constant integer (^_^|||)";

                    throw CompileError(
                        EX_TYPE,
                        msg,
                        _fileName,
                        getLine(n->line),
                        n->line,
                        n->col,
                        static_cast<int>(n->index->toString().size())
                    );
                }
            } else if (objType.rfind("Dict<", 0) == 0 ||
                       objType.rfind("FinalDict<", 0) == 0) {
                auto parts = extractTypeArgs(objType);
                if (parts.size() == 2) {
                    std::string expectedKey = parts[0];
                    std::string actualKey = inferExprType(n->index);
                    if (!typeCompatible(actualKey, expectedKey)) {
                        // ??1?
                        throw CompileError(EX_TYPE, 
                            "dict key must be '" + expectedKey + "', not '" + actualKey + "'", 
                            _fileName, getLine(n->line), n->line, n->col, 1);
                    }
                }
            } else if (isPointTypeName(objType)) {
                std::string actualIndex = inferExprType(n->index);
                if (!isIntegerType(actualIndex) && actualIndex != "?") {
                    throwAtPos(EX_TYPE,
                        "Point index must be an integer, not '" + displayTypeName(actualIndex) + "'",
                        n->line, n->indexCol > 0 ? n->indexCol : n->col,
                        n->indexLen > 0 ? n->indexLen : 1);
                }
            } else if (classHasMagic(objType, "_index_")) {
                if (n->isAssignmentTarget) {
                    // Class[i] = value is checked after RHS type is known.
                    n->magicIndexReturnType = "?";
                } else {
                    std::string actualIndex = inferExprType(n->index);
                    auto overloads = collectClassIndexOverloads(magicShortClass(objType));
                    const MagicIndexOverload* picked =
                        pickIndexOverload(overloads, 1, actualIndex);
                    if (!picked) {
                        throwAtPos(EX_TYPE,
                            "no matching '_index_' getter for '" + displayTypeName(objType) +
                            "' with index type '" + displayTypeName(actualIndex) + "'",
                            n->line, n->indexCol > 0 ? n->indexCol : n->col,
                            n->indexLen > 0 ? n->indexLen : 1);
                    }
                    n->magicIndexReturnType = picked->second;
                    n->magicIndexParamType = picked->first[0].type;
                }
            } else if (objType.rfind("List<", 0) == 0 || objType.rfind("FinalList<", 0) == 0) {
                std::string actualIndex = inferExprType(n->index);
                if (!isIntegerType(actualIndex) && actualIndex != "?") {
                    // ??1
                    throw CompileError(EX_TYPE, 
                        "list index must be an integer, not '" + actualIndex + "'", 
                        _fileName, getLine(n->line), n->line, n->col, 1);
                }
            } else if (objType == "string") {
                // ??stringing::operator[] ?
            } else if (objType == "any" || objType == "?" || objType.empty()) {
                // ?any / 1?List / String / Dict?
            } else {
                // ? / bool / char / ??
                std::string msg = "'" + displayTypeName(objType)
                                + "' is not subscriptable";
                throw CompileError(EX_TYPE, msg,
                    _fileName, getLine(n->line), n->line, n->col,
                    1, msg);
            }
            return;
        }

        // is?
        if (auto n = std::dynamic_pointer_cast<IsNode>(node)){
            typeCheckExpr(n->expr);
            checkIsTargetType(*n);
            return;
        }

        // new?+ ?
        if (auto n = std::dynamic_pointer_cast<NewNode>(node)){
            for (auto& arg : n->args) {
                if (auto r = std::dynamic_pointer_cast<RefArgNode>(arg)) r->isCallArgument = true;
                else if (auto na = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                    if (auto r = std::dynamic_pointer_cast<RefArgNode>(na->value)) r->isCallArgument = true;
                }
            }
            for (const auto& a : n->args) typeCheckExpr(a);
            checkNewClassExists(*n);
            checkNewArgCount(*n);
            checkNewArgs(*n);
            return;
        }

        // ?17?
        if (auto n = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            typeCheckExpr(n->object);
            n->objectType = inferExprType(n->object);

            // Field read/write accessors (instance and static class fields).
            if (!std::dynamic_pointer_cast<SuperNode>(n->object)) {
                std::string accType = n->objectType;
                if (std::dynamic_pointer_cast<SelfNode>(n->object)) {
                    accType = _currentClassName;
                } else if (_inAppendContext && std::dynamic_pointer_cast<OtherNode>(n->object)) {
                    accType = _currentAppendHostClass;
                }
                if (n->namespaceAccess) {
                    accType.clear();
                    if (auto ov = std::dynamic_pointer_cast<VariableNode>(n->object)) {
                        if (_knownClasses.count(ov->name) || _knownClasses.count(lastTypeSegment(ov->name)))
                            accType = ov->name;
                    }
                }
                VarAccessBinding accBinding;
                if (!accType.empty() &&
                    lookupClassAccessorBinding(accType, n->member, accBinding) && accBinding.spec &&
                    (!n->namespaceAccess || accBinding.isStatic)) {
                    const auto& sp = accBinding.spec;
                    const bool isRaw = n->isAddressTarget ||
                                       (_activeAccessorSpec && sp == _activeAccessorSpec &&
                                       _activeAccessorIsField && _activeAccessorVar == n->member &&
                                       std::dynamic_pointer_cast<SelfNode>(n->object));
                    if (isRaw) {
                        n->accessorRaw = true;
                    } else if (n->isAssignmentTarget) {
                        if (!sp->write) {
                            throwAtPos(EX_NAME,
                                "field '" + n->member + "' is read-only: cannot assign to it",
                                n->line, n->col, (int)n->member.size());
                        }
                        n->accessor = sp;
                    } else {
                        if (!sp->read) {
                            throwAtPos(EX_NAME,
                                "field '" + n->member + "' is write-only: cannot read it",
                                n->line, n->col, (int)n->member.size());
                        }
                        if (sp->readBody) {
                            n->accessor = sp;
                            n->accessorUseGetter = true;
                        }
                    }
                }
            }

            // ??object ?optional?
            if (!n->objectType.empty() && n->objectType.back() == '?'){
                // ?object ?VariableNode ?needsDeref17?
                bool alreadyWrapped = false;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->object)){
                    if (v->needsDeref && !v->forceNoDeref) alreadyWrapped = true;
                }
                if (!alreadyWrapped){
                    n->objectNeedsDeref = true;
                }
            }

            // ??isPointerAccessect ?/ ???-> ?
            {
                std::string shortT = lastTypeSegment(n->objectType);
                while (!shortT.empty() && shortT.back() == '?') shortT.pop_back();
                if (vox_abstract_classes().count(shortT) > 0
                    || vox_has_subclasses().count(shortT) > 0) {
                    n->isPointerAccess = true;
                }
            }

            // ?append ?other.xxx ?public ?append ?
            if (_inAppendContext && std::dynamic_pointer_cast<OtherNode>(n->object)){

                // 1) other.xxx ?_appendMethods
                auto cmIt = _classMembers.find(_currentAppendHostClass);
                if (cmIt != _classMembers.end() && cmIt->second.count(n->member) == 0){

                    // ?append ???
                    if (_appendMethods.count(_currentAppendHostClass) &&
                        _appendMethods[_currentAppendHostClass].count(n->member)){
                        throwAtPos(EX_NAME,
                            "'" + n->member + "' is an Append method, not a member of '" +
                            _currentAppendHostClass + "'.\n"
                            "  Use 'self." + n->member + "()' or '" + n->member +
                            "()' to call it; 'other' can only access members of the "
                            "host class.",
                            n->line, n->col, (int)n->member.size());
                    }
                    throwAtPos(EX_NAME,
                        "class '" + _currentAppendHostClass +
                        "' has no member named '" + n->member + "'",
                            n->line, n->col, (int)n->member.size());
                }

                // 2) public / friend / read-write permissions
                bool friendAllowed = false;
                auto fit = _appendFriendInfo.find(_currentAppendHostClass);
                bool isWrite = n->isAssignmentTarget;
                if (fit != _appendFriendInfo.end()) {
                    const auto& fi = fit->second;
                    bool explicitPerm = false;
                    FriendPermission fp{true, true};
                    std::string friendName;
                    if (fi.hasWildcardPerm) {
                        explicitPerm = true; fp = fi.wildcardPerm; friendName = "*";
                    } else {
                        auto mp = fi.perms.find(n->member);
                        if (mp != fi.perms.end()) { explicitPerm = true; fp = mp->second; friendName = n->member; }
                        else {
                            auto mm = fi.perms.find(_currentAppendMethodName);
                            if (mm != fi.perms.end()) { explicitPerm = true; fp = mm->second; friendName = _currentAppendMethodName; }
                        }
                    }
                    if (explicitPerm) {
                        if (isWrite && !fp.write) {
                            throwAtPos(EX_NAME,
                                "friend '" + friendName + "' is read-only: cannot assign to '" +
                                n->member + "' inside Append method '" + _currentAppendMethodName + "'",
                            n->line, n->col, (int)n->member.size());
                        }
                        if (!isWrite && !fp.read) {
                            throwAtPos(EX_NAME,
                                "friend '" + friendName + "' is write-only: cannot read '" +
                                n->member + "' inside Append method '" + _currentAppendMethodName + "'",
                            n->line, n->col, (int)n->member.size());
                        }
                        friendAllowed = true;
                    } else {
                        friendAllowed = fi.allowAll || fi.methodFriends.count(_currentAppendMethodName) > 0 ||
                                        fi.memberFriends.count(n->member) > 0;
                    }
                }
                if (!friendAllowed){
                    auto pit = _classPublicMembers.find(_currentAppendHostClass);
                    if (pit != _classPublicMembers.end() && pit->second.count(n->member) == 0){
                        throwAtPos(EX_NAME,
                            "cannot access non-public member '" + n->member +
                            "' of class '" + _currentAppendHostClass +
                            "' inside 'Append class' block" +
                            (fit != _appendFriendInfo.end()
                                ? " (this Append method is not in the friend list)"
                                : ""),
                            n->line, n->col, (int)n->member.size());
                    }
                }
            }

            // ??Aect ?VariableNode            }

            // ??Aect ?VariableNode ?namespace ?+ ?
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->object)){
                std::string objType = lookupVarType(v->name);
                // ow? / List<int>? ?
                if (objType != "?" && !objType.empty() && objType.back() == '?'){
                    v->needsDeref = true;
                    v->forceNoDeref = false;
                    objType.pop_back();
                }

                // ???
                std::string shortName = lastTypeSegment(v->name);
                bool isKnownClass = _knownClasses.count(v->name) > 0 || _knownClasses.count(shortName) > 0;
                bool isLocal = objType != "?";  // jType ?

                if (isKnownClass && !isLocal) {
                    std::string cls = lastTypeSegment(v->name);
                    auto it = _classMembers.find(cls);
                    
                    // 171?append ?
                    bool isAppendMember = false;
                    if (_appendMethods.count(cls) && _appendMethods[cls].count(n->member)) {
                        isAppendMember = true;
                    }

                    if (!isAppendMember && it != _classMembers.end() && it->second.count(n->member) == 0){
                        throw CompileError(EX_NAME,
                            "class '" + cls + "' has no static member named '" + n->member + "'",
                            _fileName, getLine(n->line), n->line, n->col,
                            (int)n->member.size(), "has no member");
                    }
                }
                // ?e / self.e / character.e ?
                if (n->namespaceAccess){
                    std::string nsName = v->name;
                    std::string fullSig = nsName + "::" + n->member;
                    bool isSignal = (_signalSignatures.count(fullSig) > 0)
                                  || (_signalSignatures.count(nsName + "." + n->member) > 0)
                                  || (_signalSignatures.count(n->member) > 0);
                    if (isSignal) return;
                }

                // namespace s.x / s.s2.x / window.draw
                if (n->namespaceAccess){
                    std::string ns;
                    if (auto ov = std::dynamic_pointer_cast<VariableNode>(n->object)){
                        ns = ov->name;
                    } else if (auto om = std::dynamic_pointer_cast<MemberAccessNode>(n->object)){
                        if (om->namespaceAccess){
                            std::string raw = pathTextOf(om);
                            std::string fixed;
                            for (char c : raw){
                                if (c == '.') fixed += "::";
                                else          fixed += c;
                            }
                            ns = fixed;
                        }
                    }
                    if (!ns.empty()){
                        auto it = _namespaceMembers.find(ns);
                        if (it == _namespaceMembers.end()){
                            // ox_mod_Code_window_ui ?ui?
                            for (const auto& kv : _namespaceMembers){
                                auto pos = kv.first.rfind("::");
                                std::string shortNs = (pos == std::string::npos)
                                                    ? kv.first : kv.first.substr(pos + 2);
                                if (shortNs == ns){
                                    it = _namespaceMembers.find(kv.first);
                                    break;
                                }
                            }
                        }
                        if (it != _namespaceMembers.end() && it->second.count(n->member) == 0){
                            std::string displayNs = displayNamespaceName(ns);

                            // ?me.time() ??'now'
                            std::string suggestion;
                            {
                                int best = 3;
                                for (const auto& cand : it->second){
                                    int d = editDistance(n->member, cand);
                                    if (d < best){ best = d; suggestion = cand; }
                                }
                            }

                            // ??hint?>member ?
                            std::string hint;
                            {
                                const std::string& nm = n->member;
                                bool isTopLevelFunc =
                                    _voxFunctionNames.count(nm) > 0 ||
                                    _externFunctions.count(nm) > 0 ||
                                    _functionSignatures.count(nm) > 0;
                                bool isTopLevelVar  = _globalVarNames.count(nm) > 0;
                                bool isTopLevelType =
                                    _knownClasses.count(nm) > 0 ||
                                    _knownInterfaces.count(nm) > 0 ||
                                    _knownEnums.count(nm) > 0;

                                if (isTopLevelFunc){
                                    hint = "\n  (hint: '" + nm + "' is a top-level function ?"
                                         "just write '" + nm + "(...)' without the '"
                                         + displayNs + ".' prefix)";
                                } else if (isTopLevelVar){
                                    hint = "\n  (hint: '" + nm + "' is a top-level variable ?"
                                         "just write '" + nm + "' without the '"
                                         + displayNs + ".' prefix)";
                                } else if (isTopLevelType){
                                    hint = "\n  (hint: '" + nm + "' is a top-level type ?"
                                         "just write '" + nm + "' without the '"
                                         + displayNs + ".' prefix)";
                                } else if (!suggestion.empty()){
                                    hint = "\n  (hint: did you mean '" + suggestion + "'?)";
                                }
                            }

                            bool isModuleNs = ns.rfind("vox_mod_", 0) == 0;
                            std::string msg = (isModuleNs ? "module '" : "namespace '")
                                            + displayNs + "' has no member '"
                                            + n->member + "'" + hint;

                            // ??tokene.time()?
                            //   ?lineStr.find(member) ?
                            std::string lineStr = getLine(n->line);
                            int errCol = 0, errLen = 1;
                            if (!n->member.empty()){
                                errLen = (int)n->member.size();
                                errCol = -1;
                                for (int candCol : { n->col, n->col - 1 }){
                                    if (candCol >= 0 &&
                                        candCol + errLen <= (int)lineStr.size() &&
                                        lineStr.compare(candCol, errLen, n->member) == 0){
                                        errCol = candCol;
                                        break;
                                    }
                                }
                                if (errCol < 0){
                                    int pos = (int)lineStr.find(n->member);
                                    errCol = pos >= 0 ? pos : 0;
                                }
                            }
                            throw CompileError(EX_NAME, msg,
                                _fileName, lineStr, n->line, errCol, errLen,
                                "unknown member");
                        }
                    }
                }
                // .v / obj.field
                else if (!objType.empty() && objType != "?"){
                    std::string cls = lastTypeSegment(objType);

                    // Append ?
                    bool isAppendMember = false;
                    if (_appendMethods.count(cls) && _appendMethods[cls].count(n->member)) {
                        isAppendMember = true;
                    }

                    auto it = _classMembers.find(cls);
                    if (!isAppendMember && it != _classMembers.end() && it->second.count(n->member) == 0){
                        throw CompileError(EX_NAME,
                            "class '" + cls + "' has no member named '" + n->member + "'",
                            _fileName, getLine(n->line), n->line, n->col,
                            (int)n->member.size(), "has no member");
                    }

                    // private ?
                    if (!_inAppendContext && cls != _currentClassName){
                        auto pit = _classPublicMembers.find(cls);
                        if (pit != _classPublicMembers.end() && pit->second.count(n->member) == 0){
                            auto fit = _classInstanceFields.find(cls);
                            if (fit != _classInstanceFields.end() && fit->second.count(n->member) > 0){
                                throw CompileError(EX_NAME,
                                    "'" + n->member + "' is private in class '" + cls + "'; "
                                    "access it through a public method or use CanAppend/Append "
                                    "with 'friend'",
                                    _fileName, getLine(n->line), n->line, n->col,
                                    (int)n->member.size(), "private member");
                            }
                        }
                    }
                }
                return;
            }
            // ?Bect ?self ??Append ?
            else if (std::dynamic_pointer_cast<SelfNode>(n->object)){
                if (!_currentClassName.empty()){
                    bool isAppendMember =
                        _inAppendContext &&
                        _appendMethods.count(_currentClassName) &&
                        _appendMethods[_currentClassName].count(n->member);

                    auto membersIt = _classMembers.find(_currentClassName);
                    if (!isAppendMember &&
                        membersIt != _classMembers.end() &&
                        membersIt->second.count(n->member) == 0){
                        throw CompileError(
                            EX_NAME,
                            "class '" + _currentClassName +
                            "' has no member named '" + n->member + "'",
                            _fileName, getLine(n->line), n->line, n->col,
                            static_cast<int>(n->member.size()), "has no member");
                    }

                    // Append ?self ?
                    // friend ?other.member ?
                    if (_inAppendContext && !isAppendMember){
                        auto publicIt =
                            _classPublicMembers.find(_currentAppendHostClass);
                        if (publicIt != _classPublicMembers.end() &&
                            publicIt->second.count(n->member) == 0){
                            throw CompileError(
                                EX_NAME,
                                "cannot access non-public member '" + n->member +
                                "' of class '" + _currentAppendHostClass +
                                "' through 'self' inside 'Append class'",
                                _fileName, getLine(n->line), n->line, n->col,
                                static_cast<int>(n->member.size()),
                                "private member");
                        }
                    }
                }
            }
            // ?Cect ?new ClassName() ?ClassName() ??
            else if (auto nn = std::dynamic_pointer_cast<NewNode>(n->object)) {
                std::string cls = lastTypeSegment(nn->className);
                auto it = _classMembers.find(cls);
                if (it != _classMembers.end() && it->second.count(n->member) == 0){
                    // ??raise?throw 
                    throw CompileError(EX_NAME,
                        "class '" + cls + "' has no member named '" + n->member + "'",
                        _fileName, getLine(n->line), n->line, n->col, (int)n->member.size());
                }
            }
            // ??Eect ?super ??
            else if (auto sn = std::dynamic_pointer_cast<SuperNode>(n->object)) {
                std::string baseCls = lastTypeSegment(sn->superClass);
                auto it = _classMembers.find(baseCls);
                if (it != _classMembers.end() && it->second.count(n->member) == 0){
                    throw CompileError(EX_NAME, "base class '" + baseCls + "' has no member named '" + n->member + "'", _fileName, getLine(n->line), n->line, n->col, (int)n->member.size(), "has no member");
                }
            }
            // ??Fect ?other ??
            else if (std::dynamic_pointer_cast<OtherNode>(n->object)) {
                if (_inAppendContext && !_currentAppendHostClass.empty()) {
                    auto it = _classMembers.find(_currentAppendHostClass);
                    if (it != _classMembers.end() && it->second.count(n->member) == 0) {
                        if (_appendMethods.count(_currentAppendHostClass) && _appendMethods[_currentAppendHostClass].count(n->member)) {
                            throw CompileError(EX_NAME, "'" + n->member + "' is an Append method, not a member of '" + _currentAppendHostClass + "'. Use 'self." + n->member + "()'.", _fileName, getLine(n->line), n->line, n->col, (int)n->member.size(), "not a member");
                        }
                        throw CompileError(EX_NAME, "class '" + _currentAppendHostClass + "' has no member named '" + n->member + "'", _fileName, getLine(n->line), n->line, n->col, (int)n->member.size(), "has no member");
                    }
                }
            }
            else if (auto call = std::dynamic_pointer_cast<CallNode>(n->object)) {
                // File("xxx") ?
                std::string cls = callCalleeName(call->callee);
                auto it = _classMembers.find(cls);
                if (it != _classMembers.end() && it->second.count(n->member) == 0){
                    // ??raise?throw 
                    throw CompileError(EX_NAME,
                        "class '" + cls + "' has no member named '" + n->member + "'",
                        _fileName, getLine(n->line), n->line, n->col, (int)n->member.size());
                }
            }
            return;
        }

        // ??(a = 1; expr) ?
        //   ExpressionStatementNode ?
        //   ?vox_g_ st ?
        //   typeCheckStmt ?AssignmentNode ?
        if (std::dynamic_pointer_cast<AssignmentNode>(node)){
            typeCheckStmt(node);
            return;
        }

        // ?(a = 1; expr) ?
        //   ?vox_g_ st ?typeCheckStmt ?
        //   ?
        //   ??int t = 5; t * 2)?
        //     ?stmts + last?lambda ?
        if (std::dynamic_pointer_cast<SelfSharedNode>(node)) return;

        if (auto n = std::dynamic_pointer_cast<DeleteNode>(node)) {
            if (!n->target) return;
            const bool selfTarget = std::dynamic_pointer_cast<SelfNode>(n->target) != nullptr;
            const bool otherTarget = std::dynamic_pointer_cast<OtherNode>(n->target) != nullptr;
            std::string cls;
            if (selfTarget) {
                cls = _inAppendContext ? _currentAppendHostClass : _currentClassName;
            } else if (otherTarget) {
                cls = _currentAppendHostClass;
            } else {
                typeCheckExpr(n->target);
                std::string tt = inferExprType(n->target);
                while (!tt.empty() && (tt.back() == '?' || tt.back() == '&')) tt.pop_back();
                auto lt = tt.find('<');
                if (lt != std::string::npos) tt = tt.substr(0, lt);
                auto ns = tt.rfind("::");
                cls = (ns == std::string::npos) ? tt : tt.substr(ns + 2);
            }
            auto cm = _classMembers.find(cls);
            if (cls.empty() || cls == "?" || cm == _classMembers.end() || !cm->second.count("_del_")) {
                throwAtPos(EX_TYPE,
                    "cannot delete '" + cls + "': class does not define a _del_ destructor",
                    n->line, n->col, n->len);
            }
            const bool direct = selfTarget || otherTarget;
            if (!direct) {
                if (!vox_is_shared_owned(cls)) {
                    throwAtPos(EX_TYPE,
                        "cannot delete value of class '" + cls + "': only shared-owned classes with _del_ can be deleted",
                        n->line, n->col, n->len);
                }
                if (!std::dynamic_pointer_cast<VariableNode>(n->target) &&
                    !std::dynamic_pointer_cast<MemberAccessNode>(n->target) &&
                    !std::dynamic_pointer_cast<IndexNode>(n->target)) {
                    throwAtPos(EX_TYPE,
                        "'delete' expects a variable, field, index, self, or other as its target",
                        n->line, n->col, n->len);
                }
                n->sharedTarget = true;
            }
            return;
        }

        if (auto n = std::dynamic_pointer_cast<BlockExprNode>(node)){
            auto checkLastAssignmentResult = [&](const AstNodePtr& lastNode) {
                if (!lastNode || !_inAppendContext) return;
                auto as = std::dynamic_pointer_cast<AssignmentNode>(lastNode);
                if (!as) return;
                auto m = std::dynamic_pointer_cast<MemberAccessNode>(as->target);
                if (!m || !std::dynamic_pointer_cast<OtherNode>(m->object)) return;
                auto fit = _appendFriendInfo.find(_currentAppendHostClass);
                if (fit == _appendFriendInfo.end()) return;
                bool explicitPerm = false;
                FriendPermission fp{true, true};
                std::string friendName;
                if (fit->second.hasWildcardPerm) {
                    explicitPerm = true; fp = fit->second.wildcardPerm; friendName = "*";
                } else {
                    auto mp = fit->second.perms.find(m->member);
                    if (mp != fit->second.perms.end()) { explicitPerm = true; fp = mp->second; friendName = m->member; }
                    else {
                        auto mm = fit->second.perms.find(_currentAppendMethodName);
                        if (mm != fit->second.perms.end()) { explicitPerm = true; fp = mm->second; friendName = _currentAppendMethodName; }
                    }
                }
                if (explicitPerm && !fp.read && fp.write) {
                    throwAtPos(EX_NAME,
                        "friend '" + friendName + "' is write-only: cannot use the result of assignment to '" +
                        m->member + "' inside Append method '" + _currentAppendMethodName + "'",
                        m->line, m->col, (int)m->member.size());
                }
            };
            if (n->stmts){
                _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
                _constScopeStack.push_back({});
                for (const auto& s : n->stmts->statements) typeCheckStmt(s);
                checkLastAssignmentResult(n->last);
                if (n->last) typeCheckExpr(n->last);
                _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
                _constScopeStack.pop_back();
            } else if (n->last){
                checkLastAssignmentResult(n->last);
                typeCheckExpr(n->last);
            }
            return;
        }

        for (const auto& c : getChildren(node)) typeCheckExpr(c);
    }

    // ??/ self.field / obj.field?
    std::string computeAssignTargetType(const AstNodePtr& target) {
        if (!target) return "";

        // 1S?
        if (auto v = std::dynamic_pointer_cast<VariableNode>(target)){
            return lookupVarType(v->name);
        }

        // elf.field / ns.var / obj.field
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(target)){
            // self.field
            if (std::dynamic_pointer_cast<SelfNode>(m->object)
                && !_currentClassName.empty()){
                auto fit = _classFieldTypes.find(_currentClassName);
                if (fit != _classFieldTypes.end()){
                    auto ft = fit->second.find(m->member);
                    if (ft != fit->second.end()) return ft->second;
                }
                return "";
            }
            // ?namespace ?x / s.s2.x / window.draw
            if (m->namespaceAccess){
                std::string raw = pathTextOf(m->object);
                std::string nsPath;
                for (char c : raw){
                    if (c == '.') nsPath += "::";
                    else          nsPath += c;
                }
                auto lookup = [&](const std::string& key) -> std::string {
                    auto it = _namespaceVars.find(key);
                    if (it == _namespaceVars.end()) return "";
                    auto vt = it->second.find(m->member);
                    if (vt == it->second.end()) return "";
                    return vt->second;
                };
                std::string t = lookup(nsPath);
                if (!t.empty()) return t;
                // ::s2 ?s2?
                std::string shortNs;
                auto pos = nsPath.rfind("::");
                if (pos != std::string::npos) shortNs = nsPath.substr(pos + 2);
                else                          shortNs = nsPath;
                return lookup(shortNs);
            }
            // other.field inside an Append method
            if (_inAppendContext && std::dynamic_pointer_cast<OtherNode>(m->object)) {
                auto fit = _classFieldTypes.find(_currentAppendHostClass);
                if (fit != _classFieldTypes.end()) {
                    auto ft = fit->second.find(m->member);
                    if (ft != fit->second.end()) return ft->second;
                }
            }
            // obj.field?obj ?
            if (auto ov = std::dynamic_pointer_cast<VariableNode>(m->object)){
                std::string objType = lookupVarType(ov->name);
                if (objType.empty() || objType == "?") return "";
                std::string cls = lastTypeSegment(objType);
                auto fit = _classFieldTypes.find(cls);
                if (fit != _classFieldTypes.end()){
                    auto ft = fit->second.find(m->member);
                    if (ft != fit->second.end()) return ft->second;
                }
            }
            return "";
        }

        // ?
        if (auto ix = std::dynamic_pointer_cast<IndexNode>(target)){
            return inferExprType(ix);
        }

        return "";
    }

    // ??const?/ ?/ self.field / x[0]?
    void checkConstTarget(const AstNodePtr& target, int line){
        if (!target) return;

        // 1. 1Sx = ...
        if (auto v = std::dynamic_pointer_cast<VariableNode>(target)){
            std::string nm = v->name;
            static const std::string voxPrefix = "vox_g_";
            if (nm.size() > voxPrefix.size() && nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                nm = nm.substr(voxPrefix.size());
            }
            if (isConstVar(nm)){
                std::string lineStr = getLine(line);
                int col = (int)lineStr.find(nm);
                if (col < 0) col = v->col;
                throw CompileError(EX_VALUE,
                    "cannot assign to const variable '" + nm + "'",
                    _fileName, lineStr, line, col, (int)nm.size(), "const variable");
            }
            return;
        }

        // 2. bj.field / self.field
        if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(target)){
            // ?const ?self ?
            if (_currentConstMethod && std::dynamic_pointer_cast<SelfNode>(ma->object)){
                std::string lineStr = getLine(line);
                int col = (int)lineStr.find(ma->member);
                if (col < 0) col = ma->col;
                throw CompileError(EX_VALUE,
                    "cannot assign to '" + ma->member + "' inside a const method",
                    _fileName, lineStr, line, col, (int)ma->member.size(),
                    "const method");
            }

            std::string objType;
            if (auto ov = std::dynamic_pointer_cast<VariableNode>(ma->object)){
                objType = lookupVarType(ov->name);
            } else if (std::dynamic_pointer_cast<SelfNode>(ma->object)){
                objType = _currentClassName;
            }
            if (!objType.empty() && objType != "?"){
                std::string cls = lastTypeSegment(objType);
                auto it = _classConstFields.find(cls);
                if (it != _classConstFields.end() && it->second.count(ma->member)){
                    std::string lineStr = getLine(line);
                    int col = (int)lineStr.find(ma->member);
                    if (col < 0) col = ma->col;
                    throw CompileError(EX_VALUE,
                        "cannot assign to const field '" + cls + "." + ma->member + "'",
                        _fileName, lineStr, line, col, (int)ma->member.size(), "const field");
                }
            }
            // ?object?a ?const?b = ... ?
            checkConstTarget(ma->object, line);
            return;
        }

        // 3. [0] = ...
        if (auto ix = std::dynamic_pointer_cast<IndexNode>(target)){
            // ?FinalList / FinalDict dd ?
            //   ?[] / at() ?
            std::string objType = inferExprType(ix->object);
            std::string base = objType;
            while (!base.empty() && (base.back() == '?' || base.back() == '&')){
                base.pop_back();
            }
            auto lt = base.find('<');
            if (lt != std::string::npos) base = base.substr(0, lt);
            auto ns = base.rfind("::");
            if (ns != std::string::npos) base = base.substr(ns + 2);

            if (base == "FinalList" || base == "FinalDict"){
                std::string lineStr = getLine(ix->line);
                int col = (int)lineStr.find("[");
                if (col < 0) col = ix->col;
                throw CompileError(EX_VALUE,
                    "cannot assign to an element of " + base +
                    " ?it is a read-only view; use a List/Dict if you need mutation",
                    _fileName, lineStr, ix->line, col, 1, "read-only container");
            }

            // ?
            checkConstTarget(ix->object, line);
            return;
        }
    }
    
    static bool sameSignature(const std::vector<Param>& a, const std::vector<Param>& b){
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i){
            if (a[i].type       != b[i].type)       return false;
            if (a[i].isRef      != b[i].isRef)      return false;
            if (a[i].isVariadic != b[i].isVariadic) return false;
        }
        return true;
    }

    void typeCheckAccessorBody(const std::string& varName,
                               const std::string& typeName,
                               const std::shared_ptr<VarAccessSpec>& sp,
                               bool isField,
                               const std::string& ownerClass) {
        if (!sp) return;
        auto checkOne = [&](const AstNodePtr& body, bool isWrite) {
            if (!body) return;
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            if (isWrite) {
                _typeScopeStack.back()["value"] = typeName;
                _accessorScopeStack.back()["value"] = VarAccessBinding{};
            }
            std::string savedRet = _semCurrentReturnType;
            _semCurrentReturnType = isWrite ? "void" : typeName;
            std::shared_ptr<VarAccessSpec> savedSpec = _activeAccessorSpec;
            std::string savedVar = _activeAccessorVar;
            bool savedField = _activeAccessorIsField;
            _activeAccessorSpec = sp;
            _activeAccessorVar = varName;
            _activeAccessorIsField = isField;
            typeCheckStmt(body);
            _activeAccessorSpec = savedSpec;
            _activeAccessorVar = savedVar;
            _activeAccessorIsField = savedField;
            _semCurrentReturnType = savedRet;
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
        };
        if (sp->readBody) {
            bool hasValueReturn = false;
            std::function<void(const AstNodePtr&)> scan = [&](const AstNodePtr& nd) {
                if (!nd) return;
                if (auto r = std::dynamic_pointer_cast<ReturnNode>(nd)) {
                    if (r->expression) hasValueReturn = true;
                }
                for (const auto& c : getChildren(nd)) scan(c);
            };
            scan(sp->readBody);
            if (!hasValueReturn) {
                throwAtLine(EX_TYPE,
                    "read accessor for variable '" + varName + "' must return a value",
                    sp->readLine > 0 ? sp->readLine : 1);
            }
            checkOne(sp->readBody, false);
        }
        if (sp->writeBody) checkOne(sp->writeBody, true);
    }

    void typeCheckStmt(const AstNodePtr& node){
        if (!node) return;

        // ================= VariableDeclNode =================
        if (auto n = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            
            // ??vox_g_ ?
            if (!_isTopLevel || _nsDepth > 0) {
                n->isGlobal = false;
            }

            // ?`_del_` ve-only?List/?
            if (auto elem = moveOnlyContainerElement(n->typeName); !elem.empty()){
                const std::string varName = n->names.empty() ? std::string("?") : n->names[0];
                reportMoveOnlyInContainer("variable '" + varName + "'",
                                          n->typeName, elem, n->line, varName);
            }

            // ??/ ?.* ??
            std::string typeToCheck = n->typeName;
            
            // 1. ??
            while (!typeToCheck.empty() && typeToCheck.back() == '?') typeToCheck.pop_back();
            // 2. ?<...> (?FinalList<int> -> FinalList)
            auto ltPos = typeToCheck.find('<');
            if (ltPos != std::string::npos) typeToCheck = typeToCheck.substr(0, ltPos);
            // 3. ?(...) (?int(int) -> int)
            auto lpPos = typeToCheck.find('(');
            if (lpPos != std::string::npos) typeToCheck = typeToCheck.substr(0, lpPos);
            // 4. ?:: ?(?vox_mod_Code_ziplib::Zip -> Zip)
            auto nsPos = typeToCheck.rfind("::");
            if (nsPos != std::string::npos) typeToCheck = typeToCheck.substr(nsPos + 2);
            
            // ?
            bool isBasic = (typeToCheck == "int" || typeToCheck == "string" || typeToCheck == "bool" || 
                            typeToCheck == "char" || typeToCheck == "void" || typeToCheck == "any" ||
                            typeToCheck == "float" || typeToCheck == "double" ||
                            typeToCheck == "int8" || typeToCheck == "int16" || typeToCheck == "int32" || typeToCheck == "int64" ||
                            typeToCheck == "uint8" || typeToCheck == "uint16" || typeToCheck == "uint32" || typeToCheck == "uint64" ||
                            typeToCheck == "byte" || typeToCheck == "List" || typeToCheck == "Dict" ||
                            typeToCheck == "VoxObject" ||
                            typeToCheck == "FinalList" || typeToCheck == "FinalDict" || typeToCheck == "Exception" ||
                            typeToCheck == "tuple" || typeToCheck == "Reactive" ||
                            typeToCheck.empty() || typeToCheck == "?");

            if (!isBasic) {
                bool knownType = _knownClasses.count(typeToCheck) || 
                                 _knownInterfaces.count(typeToCheck) || 
                                 _knownEnums.count(typeToCheck) || 
                                 _knownExceptions.count(typeToCheck) || 
                                 _templateParams.count(typeToCheck);

                // ??
                if (n->typeName.find("::") != std::string::npos){
                    auto pos = n->typeName.rfind("::");
                    std::string nsPrefix = n->typeName.substr(0, pos);
                    std::string shortName = n->typeName.substr(pos + 2);
                    auto ltPos2 = shortName.find('<');
                    if (ltPos2 != std::string::npos) shortName = shortName.substr(0, ltPos2);

                    auto nsIt = _namespaceMembers.find(nsPrefix);
                    if (nsIt == _namespaceMembers.end()){
                        // ox_mod_Code_window_ui ?ui?
                        for (const auto& kv : _namespaceMembers){
                            auto p = kv.first.rfind("::");
                            std::string shortNs = (p == std::string::npos) ? kv.first : kv.first.substr(p + 2);
                            if (shortNs == nsPrefix){ nsIt = _namespaceMembers.find(kv.first); break; }
                        }
                    }
                    if (nsIt != _namespaceMembers.end() && !nsIt->second.count(shortName)){
                        throwAtLine(EX_NAME,
                            "'" + shortName + "' is not defined in namespace '" + displayNamespaceName(nsPrefix) + "'",
                            n->line);
                    }
                }
                
                // ?:: ?
                if (!knownType && n->typeName.find("::") == std::string::npos) {
                    throwAtLine(EX_NAME, "unknown type '" + displayTypeName(n->typeName) + "'", n->line);
                }

                // ?.* ?
                if (_knownClasses.count(typeToCheck)) {
                    auto cit = _classToNamespace.find(typeToCheck);
                    if (cit != _classToNamespace.end() && !cit->second.empty()) {
                        // ???namespace"??namespace ??
                        //   ?namespace ?.* ?
                        bool anyImported = false;
                        std::string firstNs;
                        for (const auto& ns : cit->second){
                            if (firstNs.empty() && !ns.empty()) firstNs = ns;
                            if (isImportAllForNs(ns) || isFromImportedName(typeToCheck, ns)){
                                anyImported = true;
                                break;
                            }
                        }
                        if (!anyImported && n->typeName.find("::") == std::string::npos){
                            throwAtLine(EX_NAME, 
                                "class '" + typeToCheck + "' is defined in namespace '" + firstNs + 
                                "', but the namespace is not imported using 'using " + firstNs + ".*;'", 
                                n->line);
                        }
                    }
                }
            }
            // =======================================================

            // ??RHS ?
            if (!n->values.empty()){
                auto typeArgs = extractTypeArgs(n->typeName);
                if (!typeArgs.empty() && !typeArgs[0].empty() && typeArgs[0] != "?"){
                    for (const auto& v : n->values){
                        auto call = std::dynamic_pointer_cast<CallNode>(v);
                        if (!call || !call->templateArgs.empty()) continue;
                        std::string calleeName = callCalleeName(call->callee);
                        if (calleeName.empty()) continue;
                        std::string shortName = calleeName;
                        auto dotPos = shortName.rfind('.');
                        if (dotPos != std::string::npos) shortName = shortName.substr(dotPos + 1);
                        auto nsPos = shortName.rfind("::");
                        if (nsPos != std::string::npos) shortName = shortName.substr(nsPos + 2);

                        // ??run(...) ?LHS ?
                        bool isRun = (shortName == "run")
                                  || (calleeName.size() >= 4 && calleeName.compare(calleeName.size()-4, 4, ".run") == 0)
                                  || (calleeName.size() >= 5 && calleeName.compare(calleeName.size()-5, 5, "::run") == 0);
                        if (isRun){
                            call->templateArgs = typeArgs;
                            continue;
                        }

                        if (_genericFunctions.count(shortName) > 0 || _genericFunctions.count(calleeName) > 0){
                            call->templateArgs = typeArgs;
                        }
                    }
                }
            }

            // ? RHS
            for (const auto& v : n->values){
                propagateListLiteralType(v, n->typeName);
            }

            // ??RHS ?NullNode
            if (n->typeName != "any"){
                for (const auto& v : n->values){
                    propagateNullType(v, n->typeName);
                }
            }

            // ??
            for (std::size_t i = 0; i < n->names.size(); ++i){
                std::string name = n->names[i];
                
                // ??
                if (_typeScopeStack.size() > 1 && _typeScopeStack.back().count(name) > 0) {
                    // ??
                    std::string lineStr = getLine(n->line);
                    int col = (int)lineStr.find(name);
                    if (col < 0) col = 0;
                    throw CompileError(EX_NAME, 
                        "variable '" + name + "' is already declared in this scope", 
                        _fileName, lineStr, n->line, col, (int)name.size(), "duplicate declaration");
                }

                // ??@reactive  Reactive<T>
                std::string actualType = n->typeName;
                if (n->isReactive){
                    actualType = "Reactive<" + actualType + ">";
                }

                // X1111?
                _typeScopeStack.back()[name] = actualType;
                _accessorScopeStack.back()[name] = VarAccessBinding{
                    (i < n->accessors.size() ? n->accessors[i] : nullptr), "", false, false
                };
                if (n->isConst){
                    _constScopeStack.back().insert(name);
                }
                if (_nsDepth == 0){
                    _varDeclLine[name] = n->line;
                }

                // 2. ?c = dV * dS?
                // ??RHS ?char?LHS ?char?
                if (i < n->values.size() && n->values[i]){

                    // ??null ?
                    if (std::dynamic_pointer_cast<NullNode>(n->values[i])) {
                        std::string t = n->typeName;
                        if (t != "any" && (t.empty() || t.back() != '?')) {
                            //  any?
                            bool isClass = _knownClasses.count(t) > 0 || _knownInterfaces.count(t) > 0
                                        || isPointTypeName(t);
                            if (!isClass) {
                                throwAtLine(EX_TYPE, 
                                      "cannot assign 'null' to non-nullable primitive type '" + t 
                                      + "'. Use '" + t + "?' instead.", 
                                      n->line);
                            }
                        }
                    }

                    if (n->typeName == "char") {
                        n->values[i] = std::make_shared<CastNode>("char", n->values[i], nullptr, n->line);
                    }

                    if (auto nn = std::dynamic_pointer_cast<NewNode>(n->values[i])) {
                        inferNewGenericType(*nn, n->typeName);
                    }

                    typeCheckExpr(n->values[i]);

                    bool isEmptyLiteral = false;
                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(n->values[i])) {
                        isEmptyLiteral = dl->keys.empty();
                    }
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(
                            n->values[i])) {
                        isEmptyLiteral = ll->items.empty();
                    }

                    if (!isEmptyLiteral){
                        propagateNullType(n->values[i], n->typeName);
                        checkExprAssignable(n->values[i], n->typeName, n->line);
                    }
                }
            }
            for (std::size_t i = 0; i < n->names.size(); ++i) {
                if (i < n->accessors.size() && n->accessors[i]) {
                    typeCheckAccessorBody(n->names[i], n->typeName, n->accessors[i], false, "");
                }
            }
            return;
        }

        // ================= FunctionDeclNode =================
        if (auto n = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            // ?typeCheck ?current().col ?raise ?
            //   ??throw CompileError?
            //   hint tribute ?
            auto locateOnLine = [&](int line, const std::string& hint)
                                -> std::pair<int,int> {
                std::string lineStr = getLine(line);
                if (lineStr.empty()) return {0, 1};
                if (!hint.empty()){
                    int c = (int)lineStr.find(hint);
                    if (c >= 0) return {c, (int)hint.size()};
                }
                int start = 0;
                while (start < (int)lineStr.size() &&
                       (lineStr[start] == ' ' || lineStr[start] == '\t')){
                    start++;
                }
                int end = (int)lineStr.size();
                while (end > start && (lineStr[end - 1] == ' ' ||
                                       lineStr[end - 1] == '\r')){
                    end--;
                }
                int len = end - start;
                if (len <= 0) len = 1;
                return {start, len};
            };
            auto locateFuncName = [&]() { return locateOnLine(n->line, n->name); };

            // ?`_del_` ?variadic ??
            checkMoveOnlySignature(n->params, n->returnType, n->line, n->name);

            // ??
            if (n->isConst) {
                auto [c, l] = locateFuncName();
                throw CompileError(EX_TYPE,
                    "'" + n->name + "' is a free function; "
                    "only class methods can be declared const",
                    _fileName, getLine(n->line), n->line, c, l,
                    "invalid const");
            }

            // ??+ ?
            if (!n->attributes.empty()) {
                n->decoratorAdapt = {};   // ?

                // ?/ ?
                if (!n->templateParams.empty()) {
                    auto [c, l] = locateFuncName();
                    throw CompileError(EX_TYPE,
                                "decorated function '" + n->name +
                                "' cannot be a template",
                                _fileName, getLine(n->line), n->line, c, l,
                                "decorator on template");
                }
                for (const auto& p : n->params) {
                    if (p.isVariadic) {
                        auto [c, l] = locateFuncName();
                        throw CompileError(EX_TYPE,
                                    "decorated function '" + n->name +
                                    "' cannot be variadic",
                                    _fileName, getLine(n->line), n->line, c, l,
                                    "decorator on variadic");
                    }
                }

                // ?
                std::string decoratedType = n->returnType + "(";
                for (std::size_t i = 0; i < n->params.size(); ++i) {
                    if (i > 0) decoratedType += ", ";
                    decoratedType += n->params[i].type;
                }
                decoratedType += ")";

                std::string actRet;
                std::vector<std::string> actParams;
                splitFunctionType(decoratedType, actRet, actParams);

                const auto& attr = n->attributes[0];
                std::string decName = attr.name;
                std::string shortName = decName;
                {
                    auto pos = shortName.rfind("::");
                    if (pos != std::string::npos) shortName = shortName.substr(pos + 2);
                }
                int errLine = attr.line > 0 ? attr.line : n->line;

                // (1) E1?modify
                if (_modifyFunctions.count(decName) == 0 &&
                    _modifyFunctions.count(shortName) == 0) {
                    auto [c, l] = locateOnLine(errLine, "");
                    throw CompileError(EX_TYPE,
                        "decorator '" + decName + "' (used on '" + n->name +
                        "') must be declared with 'modify' keyword",
                        _fileName, getLine(errLine), errLine, c, l,
                        "decorator not modify");
                }

                const auto* sigsPtr = findSignatureList(shortName);
                if (!sigsPtr || sigsPtr->empty()) {
                    // tern / ??
                } else {
                    // ?
                    std::string decoratorRet;
                    auto retIt = _functionReturnTypes.find(shortName);
                    if (retIt != _functionReturnTypes.end()) decoratorRet = retIt->second;

                    bool anyMatch = false;
                    std::string lastErr;

                    for (const auto& sig : *sigsPtr) {
                        if (sig.empty()) continue;

                        bool decParamIsAny = false;
                        std::string decParamRet;
                        std::vector<std::string> decParamParams;

                        std::string firstType  = sig[0].type;
                        std::string firstShort = lastTypeSegment(firstType);

                        if (firstShort == "any" || firstShort == "Any") {
                            // ?any ??
                            decParamIsAny = true;
                        } else if (splitFunctionType(firstType, decParamRet, decParamParams)) {
                            // ?apper ?
                            if (!decParamParams.empty()) {
                                lastErr = "first parameter of decorator '" + shortName +
                                        "' must be a zero-argument function type "
                                        "(wrapper parameters are captured via closure, so '" +
                                        firstType + "' cannot receive them); use 'any' "
                                        "to accept arbitrary signatures";
                                continue;
                            }
                            // 1
                            if (decParamRet != "void" && decParamRet != "any") {
                                if (actRet == "void") {
                                    lastErr = "impl returns void, but decorator expects '" +
                                            decParamRet + "'";
                                    continue;
                                }
                                if (!typeCompatible(actRet, decParamRet)) {
                                    lastErr = "return type mismatch: '" + actRet +
                                            "' vs '" + decParamRet + "'";
                                    continue;
                                }
                            }
                        } else {
                            lastErr = "first parameter of decorator '" + shortName +
                                    "' must be a function type or 'any', got '" +
                                    firstType + "'";
                            continue;
                        }

                        // ?vs wrapper ?
                        if (n->returnType != "void") {
                            if (decoratorRet == "void" || decoratorRet.empty()) {
                                lastErr = "decorator '" + shortName + "' returns void, but '" +
                                        n->name + "' returns '" + n->returnType +
                                        "' (cannot produce a return value)";
                                continue;
                            }
                            if (decoratorRet != "any" &&
                                !typeCompatible(n->returnType, decoratorRet)) {
                                lastErr = "decorator returns '" + decoratorRet +
                                        "', but '" + n->name + "' returns '" +
                                        n->returnType + "'";
                                continue;
                            }
                        }

                        // extra argsst(10) ?10?
                        std::size_t minA = 0, maxA = 0;
                        bool hasVar = false;
                        for (std::size_t i = 1; i < sig.size(); ++i) {
                            if (sig[i].isVariadic) { hasVar = true; continue; }
                            maxA++;
                            if (!sig[i].defaultValue) minA++;
                        }
                        if (hasVar) maxA = SIZE_MAX;
                        if (attr.args.size() < minA || attr.args.size() > maxA) {
                            lastErr = "extra arg count mismatch: expected " +
                                    std::to_string(minA) +
                                    (maxA == SIZE_MAX ? "+" : (".." + std::to_string(maxA))) +
                                    ", got " + std::to_string(attr.args.size());
                            continue;
                        }
                        bool extraOk = true;
                        std::size_t argIdx = 0;
                        for (std::size_t i = 1; i < sig.size(); ++i) {
                            if (sig[i].isVariadic) {
                                while (argIdx < attr.args.size()) {
                                    if (!isAssignable(inferExprType(attr.args[argIdx]),
                                                    sig[i].type)) { extraOk = false; break; }
                                    argIdx++;
                                }
                                break;
                            }
                            if (argIdx < attr.args.size()) {
                                if (!isAssignable(inferExprType(attr.args[argIdx]),
                                                sig[i].type)) {
                                    lastErr = "extra arg " + std::to_string(argIdx + 1) +
                                            " type mismatch: expected '" + sig[i].type + "'";
                                    extraOk = false;
                                    break;
                                }
                                argIdx++;
                            } else if (!sig[i].defaultValue) {
                                lastErr = "missing extra arg";
                                extraOk = false;
                                break;
                            }
                        }
                        if (!extraOk) continue;

                        // ?
                        n->decoratorAdapt.decParamIsAny = decParamIsAny;
                        n->decoratorAdapt.decParamRet   = decParamRet;
                        n->decoratorAdapt.decoratorRet  = decoratorRet;
                        n->decoratorAdapt.castReturn    =
                            (n->returnType != "void" && decoratorRet == "any");
                        n->decoratorAdapt.castTo        = n->returnType;
                        anyMatch = true;
                        break;
                    }

                    if (!anyMatch) {
                        auto [c, l] = locateOnLine(errLine, "");
                        throw CompileError(EX_TYPE,
                            "decorator '" + shortName + "' cannot be applied to '" +
                            n->name + "' of type '" + decoratedType + "'" +
                            (lastErr.empty() ? "" : " ?" + lastErr),
                            _fileName, getLine(errLine), errLine, c, l,
                            "decorator mismatch");
                    }
                }
            }
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});

            // ??
            std::vector<std::string> tmplAdded;
            for (const auto& p : n->templateParams){
                if (_templateParams.insert(p).second){
                    tmplAdded.push_back(p);
                }
            }

            // ??
            for (const auto& sigName : n->subscribesTo){
                std::vector<Param> sigParams;
                bool found = false;

                // ??1?`var.member` ?`var::member`
                auto dotPos = sigName.find('.');
                auto colonPos = sigName.find("::");
                std::size_t sepPos = std::string::npos;
                char sepChar = 0;
                if (dotPos != std::string::npos &&
                    (colonPos == std::string::npos || dotPos < colonPos)){
                    sepPos = dotPos;
                    sepChar = '.';
                } else if (colonPos != std::string::npos){
                    sepPos = colonPos;
                    sepChar = ':';
                }

                if (sepPos != std::string::npos){
                    std::string first = sigName.substr(0, sepPos);
                    std::string member = sigName.substr(
                        sepPos + (sepChar == ':' ? 2 : 1));

                    if (_globalVarNames.count(first) > 0){
                        std::string varType = lookupVarType(first);
                        if (!varType.empty() && varType != "?"){
                            std::string cls = lastTypeSegment(varType);
                            if (_classSignalParams.count(cls) > 0 &&
                                _classSignalParams[cls].count(member) > 0){
                                sigParams = _classSignalParams[cls][member];
                                found = true;
                            }
                        }
                    }
                }

                // ??2?
                if (!found){
                    auto sit = _signalSignatures.find(sigName);
                    if (sit == _signalSignatures.end()){
                        auto nsPos = sigName.rfind("::");
                        if (nsPos != std::string::npos){
                            sit = _signalSignatures.find(sigName.substr(nsPos + 2));
                        }
                    }
                    if (sit != _signalSignatures.end()){
                        sigParams = sit->second;
                        found = true;
                    }
                }

                // ??raise ?typeCheck ?current().cols ?END?
                //   caret  throw?
                auto locateFuncName = [&]() -> std::pair<int,int> {
                    std::string lineStr = getLine(n->line);
                    int c = (int)lineStr.find(n->name);
                    if (c < 0) c = 0;
                    int l = (int)n->name.size();
                    if (l <= 0) l = 1;
                    return {c, l};
                };

                if (!found){
                    auto [c, l] = locateFuncName();
                    throw CompileError(EX_NAME,
                          "'" + displaySignalName(sigName) + "' is not a known signal",
                          _fileName, getLine(n->line), n->line, c, l,
                          "unknown signal");
                }

                if (sigParams.size() != n->params.size()){
                    auto [c, l] = locateFuncName();
                    throw CompileError(EX_TYPE,
                          "subscriber '" + n->name + "' for signal '"
                          + displaySignalName(sigName) + "' must have "
                          + std::to_string(sigParams.size())
                          + " parameter(s), but has "
                          + std::to_string(n->params.size()),
                          _fileName, getLine(n->line), n->line, c, l,
                          "parameter count mismatch");
                }
                for (std::size_t i = 0; i < sigParams.size(); ++i){
                    if (!typeCompatible(n->params[i].type, sigParams[i].type)){
                        auto [c, l] = locateFuncName();
                        throw CompileError(EX_TYPE,
                              "subscriber '" + n->name + "' parameter "
                              + std::to_string(i + 1) + " ('"
                              + n->params[i].name + "') must be '"
                              + sigParams[i].type + "', not '"
                              + n->params[i].type + "'",
                              _fileName, getLine(n->line), n->line, c, l,
                              "parameter type mismatch");
                    }
                }
            }
            //

            std::string savedRet = _semCurrentReturnType;
            _semCurrentReturnType = n->returnType;

            // ??await
            bool hasAwait = false;
            if (n->body) {
                std::function<void(const AstNodePtr&)> checkAwait = [&](const AstNodePtr& nd) {
                    if (!nd || hasAwait) return;
                    if (std::dynamic_pointer_cast<AwaitNode>(nd)) {
                        hasAwait = true;
                        return;
                    }
                    for (const auto& c : getChildren(nd)) {
                        if (hasAwait) break;
                        checkAwait(c);
                    }
                };
                for (const auto& stmt : n->body->statements) {
                    if (hasAwait) break;
                    checkAwait(stmt);
                }
            }

            // ?1711?await ?Task<T>A17?
            bool isCoroutine = false;
            size_t tPos = _semCurrentReturnType.find("Task<");
            if (tPos != std::string::npos && hasAwait) {
                isCoroutine = true;
                size_t start = tPos + 5;
                size_t end = _semCurrentReturnType.find_last_of('>');
                if (end > start) {
                    _semCurrentReturnType = _semCurrentReturnType.substr(start, end - start);
                }
            }

            // ??Return ?co_return ?
            if (isCoroutine && n->body) {
                std::function<void(const AstNodePtr&)> markCoReturn = [&](const AstNodePtr& nd) {
                    if (!nd) return;
                    
                    // ?ambda ??
                    if (std::dynamic_pointer_cast<LambdaNode>(nd)) return;
                    if (std::dynamic_pointer_cast<NestedFunctionNode>(nd)) return;

                    if (auto ret = std::dynamic_pointer_cast<ReturnNode>(nd)) {
                        ret->isCoroutine = true;
                    }
                    for (const auto& c : getChildren(nd)) {
                        markCoReturn(c);
                    }
                };
                for (const auto& stmt : n->body->statements) {
                    markCoReturn(stmt);
                }
            }

            for (const auto& p : n->params){
                _typeScopeStack.back()[p.name] =
                    p.isVariadic ? ("List<" + p.type + ">") : p.type; _accessorScopeStack.back()[p.name] = VarAccessBinding{};
                if (p.isConst) _constScopeStack.back().insert(p.name);

                if (p.defaultValue) {
                    if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)
                        && !isNullSafeType(p.type)) {
                        throwAtLine(EX_TYPE,
                            "parameter '" + p.name + "' of type '" + p.type +
                            "' cannot default to 'null'. Use '" + p.type + "?' instead.",
                            p.line);
                    }
                    typeCheckExpr(p.defaultValue);
                }
            }
            if (n->body) for (const auto& s : n->body->statements) typeCheckStmt(s);

            _semCurrentReturnType = savedRet;

            for (const auto& p : tmplAdded){
                _templateParams.erase(p);
            }

            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= ClassNode =================
        if (auto n = std::dynamic_pointer_cast<ClassNode>(node)){
            if (n->isAppend){
                // ?typeCheck
                std::string savedCls2 = _currentClassName;
                bool savedAppend = _inAppendContext;
                std::string savedHost = _currentAppendHostClass;

                _currentClassName = n->name;
                _inAppendContext = true;
                _currentAppendHostClass = n->name;

                _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
                _constScopeStack.push_back({});

                for (const auto& m : n->methods){
                    _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
                    _constScopeStack.push_back({});

                    std::string savedRet = _semCurrentReturnType;
                    _semCurrentReturnType = m.returnType;

                    std::string savedAppendMethod = _currentAppendMethodName;
                    _currentAppendMethodName = m.name;

                    for (const auto& p : m.params){
                        _typeScopeStack.back()[p.name] =
                            p.isVariadic ? ("List<" + p.type + ">") : p.type; _accessorScopeStack.back()[p.name] = VarAccessBinding{};
                        if (p.isConst) _constScopeStack.back().insert(p.name);

                        if (p.defaultValue) {
                            if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)
                                && !isNullSafeType(p.type)) {
                                throwAtLine(EX_TYPE,
                                    "parameter '" + p.name + "' of type '" + p.type +
                                    "' cannot default to 'null'. Use '" + p.type + "?' instead.",
                                    p.line);   // ?
                            }
                            typeCheckExpr(p.defaultValue);
                        }
                    }
                    if (m.body){
                        for (const auto& s : m.body->statements){
                            typeCheckStmt(s);
                        }
                    }
                    _semCurrentReturnType = savedRet;
                    _currentAppendMethodName = savedAppendMethod;   // ??
                    _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
                    _constScopeStack.pop_back();
                }

                _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
                _constScopeStack.pop_back();

                _currentClassName = savedCls2;
                _inAppendContext = savedAppend;
                _currentAppendHostClass = savedHost;
                return;
            }

            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});

            std::string savedCls = _currentClassName;   // ?
            _currentClassName = n->name;                // ?

            // ??
            std::vector<std::string> tmplAdded;
            for (const auto& p : n->templateParams){
                if (_templateParams.insert(p).second){
                    tmplAdded.push_back(p);
                }
            }

            for (const auto& f : n->fields){
                if (auto elem = moveOnlyContainerElement(f.typeName); !elem.empty()){
                    reportMoveOnlyInContainer("field '" + f.name + "' of class '" + n->name + "'",
                                              f.typeName, elem,
                                              f.line > 0 ? f.line : n->line, f.name);
                }
                _typeScopeStack.back()[f.name] = f.typeName;
                _accessorScopeStack.back()[f.name] = VarAccessBinding{
                    f.accessor, n->name, true, f.isStatic
                };
                if (f.isConst) _constScopeStack.back().insert(f.name);
                if (f.init){
                    propagateListLiteralType(f.init, f.typeName);   // ?
                    propagateNullType(f.init, f.typeName);          // ?
                    typeCheckExpr(f.init);
                }
            }
            for (const auto& f : n->fields){
                if (f.accessor) {
                    typeCheckAccessorBody(f.name, f.typeName, f.accessor, true, n->name);
                }
            }
            for (const auto& m : n->methods){
                checkMoveOnlySignature(m.params, m.returnType,
                                       n->line, n->name + "." + m.name);

                _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
                _constScopeStack.push_back({});

                // ??const ?
                for (const auto& f : n->fields){
                    if (f.isConst) _constScopeStack.back().insert(f.name);
                }

                std::string savedRet = _semCurrentReturnType;
                _semCurrentReturnType = m.isCtor ? "" : m.returnType;
                bool savedConstMethod = _currentConstMethod;
                _currentConstMethod = m.isConst;

                for (const auto& p : m.params){
                    _typeScopeStack.back()[p.name] =
                        p.isVariadic ? ("List<" + p.type + ">") : p.type; _accessorScopeStack.back()[p.name] = VarAccessBinding{};
                    if (p.isConst) _constScopeStack.back().insert(p.name);

                    if (p.defaultValue) {
                        if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)
                            && !isNullSafeType(p.type)) {
                            throwAtLine(EX_TYPE,
                                "parameter '" + p.name + "' of type '" + p.type +
                                "' cannot default to 'null'. Use '" + p.type + "?' instead.",
                                p.line);   // ?
                        }
                        typeCheckExpr(p.defaultValue);
                    }
                }
                if (m.body) for (const auto& s : m.body->statements) typeCheckStmt(s);

                _semCurrentReturnType = savedRet;
                _currentConstMethod = savedConstMethod;
                _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
                _constScopeStack.pop_back();
            }

            for (const auto& p : tmplAdded){
                _templateParams.erase(p);
            }

            _currentClassName = savedCls;               // ??
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            // ox_mod_ ?subParser ?
            if (ns->name.compare(0, 8, "vox_mod_") == 0){
                return;
            }
            // ?namespace ??
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            _nsDepth++;
            for (const auto& s : ns->statements) typeCheckStmt(s);
            _nsDepth--;
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }
        if (std::dynamic_pointer_cast<ExternBlockNode>(node)) return;

        if (auto n = std::dynamic_pointer_cast<BlockNode>(node)){
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            for (const auto& s : n->statements) typeCheckStmt(s);
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        if (auto n = std::dynamic_pointer_cast<IfNode>(node)){
            typeCheckExpr(n->condition, false, true);   // ?
            if (n->thenBody) typeCheckStmt(n->thenBody);
            if (n->elseBranch) typeCheckStmt(n->elseBranch);
            return;
        }

        if (auto n = std::dynamic_pointer_cast<TryNode>(node)){
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            if (n->tryBody) typeCheckStmt(n->tryBody);
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            for (const auto& c : n->catches){
                _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
                _constScopeStack.push_back({});
                _typeScopeStack.back()[c.variableName] = c.exceptionType; _accessorScopeStack.back()[c.variableName] = VarAccessBinding{};
                if (c.body) typeCheckStmt(c.body);
                _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
                _constScopeStack.pop_back();
            }
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            if (n->finallyBody) typeCheckStmt(n->finallyBody);
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= SwitchNodebreak ?=================
        if (auto n = std::dynamic_pointer_cast<SwitchNode>(node)){
            if (n->expr) typeCheckExpr(n->expr);

            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            _semSwitchDepth++;
            for (const auto& c : n->cases){
                if (c.value) typeCheckExpr(c.value);
                if (c.whenCond) typeCheckExpr(c.whenCond); // ??when ?
                if (c.body)  typeCheckStmt(c.body);
            }
            _semSwitchDepth--;
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= WithNode =================
        if (auto n = std::dynamic_pointer_cast<WithNode>(node)){   // ?
            int ln = n->line;
            std::string typeToCheck = n->typeName;
            if (typeToCheck.empty() && n->init){
                typeToCheck = inferExprType(n->init);
            }
            
            if (!typeToCheck.empty() && typeToCheck != "?"){
                std::string shortType = typeToCheck;
                auto pos = shortType.rfind("::");
                if (pos != std::string::npos) shortType = shortType.substr(pos + 2);
                if (_knownClasses.count(shortType) > 0 &&
                    _classesWithWith.count(shortType) == 0){
                    throwAtLine(EX_TYPE,
                        "class '" + shortType
                        + "' must have both '_startWith_' and '_endWith_' methods to use 'with' (-_-|||)",
                        ln);
                }
            }
            typeCheckExpr(n->init);

            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});

            std::string vt = n->typeName.empty() ? "?" : n->typeName;
            if (!n->varName.empty()) {
                _typeScopeStack.back()[n->varName] = vt; _accessorScopeStack.back()[n->varName] = VarAccessBinding{};
            }

            if (n->body) typeCheckStmt(n->body);

            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // Break
        if (auto b = std::dynamic_pointer_cast<BreakNode>(node)){
            if (_semLoopDepth == 0 && _semSwitchDepth == 0){
                throwAtLine(EX_SYNTAX, "'break' outside of loop or switch ", b->line);
            }
            return;
        }
        // Continue
        if (auto c = std::dynamic_pointer_cast<ContinueNode>(node)){
            if (_semLoopDepth == 0){
                throwAtLine(EX_SYNTAX, "'continue' outside of loop", c->line);
            }
            return;
        }

        // ================= WhileNode =================
        if (auto n = std::dynamic_pointer_cast<WhileNode>(node)){
            typeCheckExpr(n->condition, false, true);   // ?
            _semLoopDepth++;
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;
            return;
        }

        // ================= DoWhileNode =================
        if (auto n = std::dynamic_pointer_cast<DoWhileNode>(node)){
            _semLoopDepth++;
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;
            typeCheckExpr(n->condition, false, true);   // ?
            return;
        }

        // ================= ForNode =================
        if (auto n = std::dynamic_pointer_cast<ForNode>(node)){
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            if (n->init) typeCheckStmt(n->init);
            if (n->cond) typeCheckExpr(n->cond);
            if (n->step) typeCheckStmt(n->step);
            _semLoopDepth++;                                // ?
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;                                // ?
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= ForeachNode =================
        if (auto n = std::dynamic_pointer_cast<ForeachNode>(node)){
            _typeScopeStack.push_back({}); _accessorScopeStack.push_back({});
            _constScopeStack.push_back({});
            for (const auto& v : n->vars){
                if (v.iterable) {
                    // ??foreach ??
                    std::string itemType = v.type;
                    if (!itemType.empty() && itemType.back() == '?') {
                        itemType = itemType.substr(0, itemType.size() - 1); // ?
                    }
                    if (!itemType.empty() && itemType != "?") {
                        propagateListLiteralType(v.iterable, "List<" + itemType + ">");
                    }
                    
                    typeCheckExpr(v.iterable);
                }
                _typeScopeStack.back()[v.name] = v.type; _accessorScopeStack.back()[v.name] = VarAccessBinding{};
            }
            _semLoopDepth++;                                // ?
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;                                // ?
            _typeScopeStack.pop_back(); _accessorScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        if (auto n = std::dynamic_pointer_cast<ExpressionStatementNode>(node)){
            // ??`A;`???
            //   ??VariableNode ??
            //   A.foo() / A + 1 ?
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->expr)){
                std::string nm = v->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() &&
                    nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                    nm = nm.substr(voxPrefix.size());
                }
                if (_knownClasses.count(nm) &&
                    _globalVarNames.count(nm) == 0 &&
                    _functionSignatures.count(nm) == 0 &&
                    _voxFunctionNames.count(nm) == 0){
                    std::string hint;
                    std::string msg = "class '" + nm + "' cannot be used as a value";

                    auto cit = _classToNamespace.find(nm);
                    if (cit != _classToNamespace.end() && !cit->second.empty()){
                        // ?namespace 
                        std::string bestNs;
                        for (const auto& ns : cit->second){
                            if (ns.empty()) continue;
                            if (bestNs.empty() || ns.size() < bestNs.size()){
                                bestNs = ns;
                            }
                        }
                        if (!bestNs.empty()){
                            std::string fullRef = bestNs + "::" + nm;
                            hint = "did you mean to declare a variable, e.g. '"
                                 + displayTypeName(fullRef) + " v = ...'?";
                        } else {
                            // ?
                            hint = "did you mean to declare a variable, e.g. '"
                                 + nm + " v = ...'?";
                        }
                    }

                    int len = (int)nm.size();
                    if (len <= 0) len = 1;
                    throw CompileError(EX_NAME, msg + (hint.empty() ? "" : "\n  (hint: " + hint + ")"),
                                       _fileName, getLine(v->line), v->line,
                                       v->col, len, "class used as value");
                }
            }
            if (n->expr) typeCheckExpr(n->expr);
            return;
        }

        // ================= ReturnNode?=================
        if (auto n = std::dynamic_pointer_cast<ReturnNode>(node)){
            if (n->expression) typeCheckExpr(n->expression);

            // ??main ?return ?
            if (n->inMain) {
                return;
            }

            if (_semCurrentReturnType.empty() || _semCurrentReturnType == "void"){
                if (n->expression){
                    // ??null?
                    if (std::dynamic_pointer_cast<NullNode>(n->expression)){
                        throwAtLine(EX_TYPE,
                            "void function cannot return 'null' ?"
                            "use a bare 'return;' instead ",
                            n->line);
                    }
                    throwAtLine(EX_TYPE, "void function cannot return a value ^_^", n->line);
                }
                return;
            }

            if (n->expression && _semCurrentReturnType != "any"){
                propagateListLiteralType(n->expression, _semCurrentReturnType);
                propagateNullType(n->expression, _semCurrentReturnType);
            }

            if (!n->expression){
                throwAtLine(EX_TYPE,
                    "function returning '" + _semCurrentReturnType
                    + "' must return a value :(",
                    n->line);
            }
            std::string actual = inferExprType(n->expression);
            if (!isAssignable(actual, _semCurrentReturnType)){
                if (actual == "any" || _semCurrentReturnType == "any") {
                    return;
                }
                std::string lineStr = getLine(n->line);
                int retCol = (int)lineStr.find("return");
                int exprCol = retCol >= 0 ? retCol + 6 : 0;
                while (exprCol < (int)lineStr.size() && (lineStr[exprCol] == ' ' || lineStr[exprCol] == '\t')) exprCol++;
                
                // ??
                int exprLen = 0;
                for (int i = exprCol; i < (int)lineStr.size(); ++i) {
                    if (lineStr[i] == ';') break;
                    exprLen++;
                }
                if (exprLen <= 0) exprLen = 1;

                throw CompileError(EX_TYPE,
                      "return type mismatch: expected '"
                      + displayTypeName(_semCurrentReturnType) + "', got '" + displayTypeName(actual) + "'",
                      _fileName, lineStr, n->line, exprCol, exprLen, "type mismatch");
            }
            wrapSharedOwnedNewConversion(n->expression, _semCurrentReturnType, n->line);
            return;
        }

        // ================= AssignmentNode?=================
        if (auto n = std::dynamic_pointer_cast<AssignmentNode>(node)){

            n->hasTrace = true;
            n->traceFile = _fileName;
            n->traceSource = getLine(n->line);

            n->traceColStart = 0;
            while (n->traceColStart < static_cast<int>(n->traceSource.size()) &&
                   (n->traceSource[n->traceColStart] == ' ' ||
                    n->traceSource[n->traceColStart] == '\t')){
                ++n->traceColStart;
            }

            n->traceColLen = static_cast<int>(n->traceSource.size()) - n->traceColStart;

            if (n->traceColLen <= 0){
                n->traceColLen = 1;
            }

            // ?1S11?
            if (!n->name.empty()){
                // ?
                std::string nm = n->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() &&
                    nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                    nm = nm.substr(voxPrefix.size());
                }

                // ?>= 1?
                bool isLocal = false;

                for (std::size_t i = 1; i < _typeScopeStack.size(); ++i){
                    if (_typeScopeStack[i].count(nm)){
                        isLocal = true;
                        break;
                    }
                }

                // ?
                if (!isLocal && _globalVarNames.count(nm) == 0 &&
                    _parseVarTypes.count(nm) > 0){
                    isLocal = true;
                }

                // ?/ ?
                bool isGlobal = _globalVarNames.count(nm) > 0;

                // ??
                if (!isLocal && !isGlobal){
                    throwAtLine(
                        EX_NAME,
                        "'" + nm + "' is not defined",
                        n->line);
                }

                // ?
                // ??Parser 1 namespace7?vox_g_ ?
                if (!isLocal && isGlobal && _isTopLevel){
                    n->name = "vox_g_" + nm;
                } else {
                    n->name = nm;   // ?
                }
            }

            if (n->target){
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(n->target)){
                    ix->isAssignmentTarget = true;
                }
                if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(n->target)){
                    ma->isAssignmentTarget = true;
                }
                if (auto vn = std::dynamic_pointer_cast<VariableNode>(n->target)){
                    vn->isAssignmentTarget = true;
                }
                // ??C++ ?
                if (std::dynamic_pointer_cast<CallNode>(n->target)){
                    throwAtLine(EX_VALUE, "cannot assign to a function call", n->line);
                }
                typeCheckExpr(n->target);
            }

            std::string lhsType;
            if (!n->name.empty()){
                lhsType = lookupVarType(n->name);
            } else if (n->target){
                lhsType = computeAssignTargetType(n->target);
            }
            n->assignTypeName = lhsType;

            // Variable/field accessor checks for this assignment.
            if (!n->name.empty()) {
                VarAccessBinding accB;
                if (lookupAccessorBinding(n->name, accB) && accB.spec) {
                    const auto& sp = accB.spec;
                    std::string plain = n->name;
                    if (plain.size() > 6 && plain.compare(0, 6, "vox_g_") == 0)
                        plain = plain.substr(6);
                    const bool isRaw = _activeAccessorSpec && sp == _activeAccessorSpec &&
                                       _activeAccessorVar == plain && !_activeAccessorVar.empty();
                    if (isRaw) {
                        n->accessorRaw = true;
                    } else {
                        if (!sp->write) {
                            throwAtPos(EX_NAME,
                                "variable '" + plain + "' is read-only: cannot assign to it",
                                n->line, n->col > 0 ? n->col : 1, (int)plain.size());
                        }
                        if (n->isCompound && !sp->read) {
                            throwAtPos(EX_NAME,
                                "variable '" + plain + "' is write-only: cannot read it in a compound assignment",
                                n->line, n->col > 0 ? n->col : 1, (int)plain.size());
                        }
                        n->accessor = sp;
                        n->accessorIsField = accB.isField;
                        n->accessorIsStatic = accB.isStatic;
                        n->accessorOwnerClass = accB.ownerClass;
                    }
                }
            } else if (n->target) {
                if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(n->target)) {
                    if (ma->accessor && !ma->accessorRaw) {
                        if (n->isCompound && !ma->accessor->read) {
                            throwAtPos(EX_NAME,
                                "field '" + ma->member + "' is write-only: cannot read it in a compound assignment",
                                ma->line, ma->col, (int)ma->member.size());
                        }
                    }
                } else if (auto vn = std::dynamic_pointer_cast<VariableNode>(n->target)) {
                    if (vn->accessor && !vn->accessorRaw) {
                        if (n->isCompound && !vn->accessor->read) {
                            throwAtPos(EX_NAME,
                                "variable '" + vn->name + "' is write-only: cannot read it in a compound assignment",
                                vn->line, vn->col, (int)vn->name.size());
                        }
                    }
                }
            }

            if (n->value){
                if (!lhsType.empty() &&
                    lhsType != "?" &&
                    lhsType != "any" &&
                    lhsType != "VoxObject"){
                    propagateListLiteralType(n->value, lhsType);
                    propagateNullType(n->value, lhsType);
                }

                typeCheckExpr(n->value);
            }

            // Class[i] = value must use a two-parameter `_index_(index, value)`.
            if (n->value) {
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(n->target)) {
                    std::string objType = inferExprType(ix->object);
                    if (classHasMagic(objType, "_index_")) {
                        int ic = ix->indexCol > 0 ? ix->indexCol : ix->col;
                        int il = ix->indexLen > 0 ? ix->indexLen : 1;
                        if (n->isCompound) {
                            throwAtPos(EX_TYPE,
                                "compound assignment through custom '_index_' is not supported",
                                ix->line, ic, il);
                        }
                        auto overloads = collectClassIndexOverloads(magicShortClass(objType));
                        bool hasSetter = false;
                        for (const auto& ov : overloads) {
                            if (ov.first.size() == 2) { hasSetter = true; break; }
                        }
                        if (!hasSetter) {
                            throwAtPos(EX_TYPE,
                                "class '" + displayTypeName(objType) +
                                "' has no two-parameter '_index_' setter; cannot assign through an index",
                                ix->line, ic, il);
                        }
                        std::string idxType = inferExprType(ix->index);
                        std::string valType = inferExprType(n->value);
                        const MagicIndexOverload* matched =
                            pickIndexOverload(overloads, 2, idxType, &valType);
                        if (!matched) {
                            throwAtPos(EX_TYPE,
                                "no matching '_index_' setter for '" + displayTypeName(objType) +
                                "' with index type '" + displayTypeName(idxType) +
                                "' and value type '" + displayTypeName(valType) + "'",
                                ix->line, ic, il);
                        }
                        ix->magicIndexSetter = true;
                        ix->magicIndexReturnType = matched->second.empty() ? "?" : matched->second;
                        ix->magicIndexParamType = matched->first[0].type;
                        ix->magicIndexValueType = matched->first[1].type;
                        lhsType = matched->first[1].type;
                        n->assignTypeName = lhsType;
                    }
                }
            }

            checkConstTarget(n->target, n->line);

            // ?ak T ?
            if (lhsType.rfind("weak ", 0) == 0) {
                n->isWeakLhs = true;
                std::string inner = lhsType.substr(5);
                if (n->value){
                    std::string actual = inferExprType(n->value);
                    // ?
                    std::string actualBase = actual;
                    if (!actualBase.empty() && actualBase.back() == '?') actualBase.pop_back();
                    // 11?eak Tull?
                    if (!typeCompatible(actualBase, inner) && actual != "null" && actual != "?"){
                        throw CompileError(EX_TYPE,
                            "cannot assign '" + displayTypeName(actual) + "' to 'weak " + displayTypeName(inner) + "'",
                            _fileName, getLine(n->line), n->line, n->col, 1, "type mismatch");
                    }
                }
                lhsType = "";   // ?
            }

            // ??null ?
            if (n->value && std::dynamic_pointer_cast<NullNode>(n->value)) {
                std::string t = lhsType;
                // ?weak ?
                if (t.rfind("weak ", 0) == 0) t = t.substr(5);

                bool isClass = _knownClasses.count(t) > 0 || 
                               _knownInterfaces.count(t) > 0 ||
                               _knownEnums.count(t) > 0 ||
                               t.rfind("List<", 0) == 0 ||
                               t.rfind("Dict<", 0) == 0 ||
                               t.rfind("Task<", 0) == 0 ||
                               t.rfind("Reactive<", 0) == 0 ||
                               isPointTypeName(t);

                if (!isClass && !t.empty() && t.back() != '?' && t != "any" && t != "?") {
                    throwAtLine(EX_TYPE, 
                          "cannot assign 'null' to non-nullable type '" + t + "'. Use '" + t + "?' instead.", 
                          n->line);
                }
            }

            // ?HS ?a = a + b
            if (n->isCompound && !n->compoundOp.empty()){
                std::string shortL = lastTypeSegment(lhsType);
                // ?weak / ? ?
                if (shortL.rfind("weak ", 0) == 0) shortL = shortL.substr(5);
                while (!shortL.empty() && shortL.back() == '?') shortL.pop_back();

                if (_knownClasses.count(shortL) > 0 || _knownInterfaces.count(shortL) > 0){
                    // ???operator+ / operator- / ...
                    n->expandCompound = true;
                }
            }

            if (!lhsType.empty() && lhsType != "?" && lhsType != "any" && lhsType != "VoxObject" && n->value){
                propagateListLiteralType(n->value, lhsType);
                propagateNullType(n->value, lhsType);
            }

            if (!lhsType.empty() && lhsType != "?" && lhsType != "any" && lhsType != "VoxObject" && n->value){
                bool isEmptyLiteral = false;

                if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(n->value)){
                    isEmptyLiteral = dl->keys.empty();
                }
                if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(n->value)){
                    isEmptyLiteral = ll->items.empty();
                }

                if (!isEmptyLiteral){
                    std::string actual = inferExprType(n->value);

                    if (isPointTypeName(lhsType) && n->isCompound) {
                        bool offsetOk = (n->compoundOp == "+=" || n->compoundOp == "-=")
                                     && isIntegerType(actual);
                        if (!offsetOk) {
                            throwAtPos(EX_TYPE,
                                "Point arithmetic only supports '+=' or '-=' with an integer offset, got '"
                                + displayTypeName(actual) + "'",
                                n->line, n->col, 1);
                        }
                    } else {
                        if (lhsType == "char" && actual == "string"){
                            n->value = std::make_shared<CastNode>("char", n->value, nullptr, n->line);
                        }

                        checkExprAssignable(n->value, lhsType, n->line);
                    }
                }
            }

            if (!lhsType.empty() && lhsType == "char" && n->value) {
                n->value = std::make_shared<CastNode>("char", n->value, nullptr, n->line);
            }

            // ??any ?toC() ?
            if (lhsType == "any" || lhsType == "VoxObject"){
                n->isAnyTarget = true;
            }

            if (!n->name.empty()) {
                std::string nm = n->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() &&
                    nm.compare(0, voxPrefix.size(), voxPrefix) == 0) {
                    nm = nm.substr(voxPrefix.size());
                }
                if (isConstVar(nm)) {
                    // ??
                    std::string lineStr = getLine(n->line);
                    int col = (int)lineStr.find(nm);
                    if (col < 0) col = current().col; // ?
                    
                    std::string msg = "cannot assign to const variable '" + nm + "'";
                    throw CompileError(EX_VALUE, msg,
                        _fileName, lineStr, n->line, col,
                        (int)nm.size(), "cannot assign to const variable");
                }
            }
            return;
        }

        // ================= AssignExprNode =================
        if (auto n = std::dynamic_pointer_cast<AssignExprNode>(node)){
            for (auto& p : n->assigns){
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(p.target)){
                    ix->isAssignmentTarget = true;
                }
                if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(p.target)){
                    ma->isAssignmentTarget = true;
                }
                if (auto vn = std::dynamic_pointer_cast<VariableNode>(p.target)){
                    vn->isAssignmentTarget = true;
                }
                if (p.target) typeCheckExpr(p.target);
                if (p.op != "=") {
                    if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(p.target)) {
                        if (ma->accessor && !ma->accessorRaw && !ma->accessor->read) {
                            throwAtPos(EX_NAME,
                                "field '" + ma->member + "' is write-only: cannot read it in a compound assignment",
                                ma->line, ma->col, (int)ma->member.size());
                        }
                    }
                    if (auto vn = std::dynamic_pointer_cast<VariableNode>(p.target)) {
                        if (vn->accessor && !vn->accessorRaw && !vn->accessor->read) {
                            throwAtPos(EX_NAME,
                                "variable '" + vn->name + "' is write-only: cannot read it in a compound assignment",
                                vn->line, vn->col, (int)vn->name.size());
                        }
                    }
                }
                if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(p.target)){
                    ma->isAssignmentTarget = false;
                }
                if (auto vn = std::dynamic_pointer_cast<VariableNode>(p.target)){
                    vn->isAssignmentTarget = false;
                }
                if (p.value) typeCheckExpr(p.value);
                checkConstTarget(p.target, p.line);

                // ? ?vs RHS ?
                std::string lhsType = computeAssignTargetType(p.target);
                if (!lhsType.empty() && lhsType != "?" &&
                    lhsType != "any" && lhsType != "VoxObject" && p.value){
                    bool isEmptyLiteral = false;

                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(p.value)){
                        isEmptyLiteral = dl->keys.empty();
                    }
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(p.value)){
                        isEmptyLiteral = ll->items.empty();
                    }

                    if (!isEmptyLiteral){
                        propagateNullType(p.value, lhsType);
                        checkExprAssignable(p.value, lhsType, p.line);
                    }
                }
            }
            if (n->finalExpr) typeCheckExpr(n->finalExpr);
            return;
        }

        if (auto n = std::dynamic_pointer_cast<RaiseNode>(node)){
            if (n->message) typeCheckExpr(n->message);
            return;
        }
        if (std::dynamic_pointer_cast<SemicolonNode>(node)) return;
        if (std::dynamic_pointer_cast<EndNode>(node))       return;

        for (const auto& c : getChildren(node)) typeCheckStmt(c);
    }

    // ========== ?==========
    void checkClassMagicMethods(ClassNode& cls){
        const std::string& selfName = cls.name;
        {
            bool hasNew = false, hasInit = false;
            std::string initRet;
            bool initValueReturn = false;
            for (const auto& m : cls.methods){
                if (m.name == "_new_") hasNew = true;
                if (m.name == "_init_"){
                    hasInit = true;
                    initRet = m.returnType;
                    std::function<void(const AstNodePtr&)> scan = [&](const AstNodePtr& n){
                        if (!n) return;
                        if (auto r = std::dynamic_pointer_cast<ReturnNode>(n)){
                            if (r->expression) initValueReturn = true;
                        }
                        for (const auto& c : getChildren(n)) scan(c);
                    };
                    scan(m.body);
                }
            }
            if (hasNew && hasInit && (initValueReturn || (!initRet.empty() && initRet != "void"))){
                throwAtLine(EX_TYPE,
                    cls.name + " cannot combine _new_ with a value-returning _init_; "
                    "_init_ must return void and use `return;` ?got '" + initRet + "'",
                    cls.line);
            }
        }
        for (auto& m : cls.methods){
            if (m.name == "_init_"){
                bool valueReturn = false;
                std::function<void(const AstNodePtr&)> scanRet = [&](const AstNodePtr& n){
                    if (!n) return;
                    if (auto r = std::dynamic_pointer_cast<ReturnNode>(n)){
                        if (r->expression) valueReturn = true;
                    }
                    for (const auto& c : getChildren(n)) scanRet(c);
                };
                scanRet(m.body);
                if (valueReturn || (!m.returnType.empty() && m.returnType != "void")){
                    throwAtLine(EX_TYPE,
                        cls.name + "._init_() must return 'void' (no return value); use _new_ for conversions",
                        m.line);
                }
                if (m.returnType.empty() || m.returnType == selfName || lastTypeSegment(m.returnType) == selfName){
                    // `self _init_` ?Vox ?C++ ?void ?
                    // ?return self?void ?return ?
                    std::function<void(const AstNodePtr&)> clearReturns =
                        [&](const AstNodePtr& n){
                            if (!n) return;
                            if (auto r = std::dynamic_pointer_cast<ReturnNode>(n)){
                                r->expression = nullptr;
                            }
                            for (const auto& c : getChildren(n)) clearReturns(c);
                        };
                    clearReturns(m.body);
                    m.returnType = "void";
                } else {
                    throwAtLine(EX_TYPE,
                        cls.name + "._init_() must return 'void' or '" + selfName +
                        "', got '" + m.returnType + "'", m.line);
                }
            }
            {
                std::function<void(const AstNodePtr&)> scanSelf = [&](const AstNodePtr& n){
                    if (!n) return;
                    if (auto selfN = std::dynamic_pointer_cast<SelfNode>(n)){
                        if (m.isStatic){
                            throwAtLine(EX_TYPE,
                                cls.name + "." + m.name + "() is static and cannot use 'self' ^^",
                                m.line);
                        }
                    }
                    if (auto ret = std::dynamic_pointer_cast<ReturnNode>(n)){
                        if (ret->expression && std::dynamic_pointer_cast<SelfNode>(ret->expression)){
                            std::string rt = m.returnType;
                            if (rt.empty()) rt = "void";
                            if (rt != "void" && rt != selfName &&
                                lastTypeSegment(rt) != selfName){
                                throwAtLine(EX_TYPE,
                                    cls.name + "." + m.name + "() returns '" + rt +
                                    "', but `return self` would return '" + selfName + "' ^^",
                                    m.line);
                            }
                        }
                    }
                    if (auto asn = std::dynamic_pointer_cast<AssignmentNode>(n)){
                        bool targetsSelf = asn->name == "self";
                        if (auto tv = std::dynamic_pointer_cast<SelfNode>(asn->target)) targetsSelf = true;
                        if (targetsSelf){
                            throwAtLine(EX_TYPE,
                                "cannot assign to 'self' inside " + cls.name + "." + m.name + "() ^^",
                                m.line);
                        }
                    }
                    for (const auto& c : getChildren(n)) scanSelf(c);
                };
                scanSelf(m.body);
            }
            if (m.isDtor){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._del_() must take 0 parameters", m.line);
                }
                if (!m.returnType.empty() && m.returnType != "void"){
                    throwAtLine(EX_TYPE, cls.name + "._del_() must return 'void', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_new_"){
                if (m.params.size() != 1){
                    throwAtLine(EX_TYPE, cls.name + "._new_() must take exactly 1 parameter", m.line);
                }
                if (m.params[0].isVariadic){
                    throwAtLine(EX_TYPE, cls.name + "._new_() parameter cannot be variadic", m.line);
                }
                // ?117?void
                if (!m.returnType.empty() && m.returnType != "void"){
                    throwAtLine(EX_TYPE,
                        cls.name + "._new_() must return 'void', got '" + m.returnType + "'",
                        m.line);
                }
            }
            else if (m.name == "_int_" || m.name == "_char_" ||
                     m.name == "_float_" || m.name == "_double_" ||
                     m.name == "_hash_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must take 0 parameters", m.line);
                }
                std::string want =
                    m.name == "_int_"   ? "int" :
                    m.name == "_char_"  ? "char" :
                    m.name == "_float_" ? "float" :
                    m.name == "_double_"? "double" : "int64";
                if (m.returnType != want){
                    throwAtLine(EX_TYPE,
                        cls.name + "." + m.name + "() must return '" + want +
                        "', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_list_" || m.name == "_finalList_" ||
                     m.name == "_dict_" || m.name == "_finalDict_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must take 0 parameters", m.line);
                }
                std::string want = m.name == "_list_" ? "List<" :
                                   m.name == "_finalList_" ? "FinalList<" :
                                   m.name == "_dict_" ? "Dict<" : "FinalDict<";
                if (m.returnType.rfind(want, 0) != 0){
                    throwAtLine(EX_TYPE,
                        cls.name + "." + m.name + "() must return '" + want + "...>', got '" +
                        m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_index_"){
                if (m.params.size() != 1 && m.params.size() != 2){
                    throwAtLine(EX_TYPE,
                        cls.name + "._index_() must take 1 parameter (index getter) or 2 parameters (index, value setter)",
                        m.line);
                }
                for (const auto& p : m.params) {
                    if (p.isVariadic){
                        throwAtLine(EX_TYPE, cls.name + "._index_() parameters cannot be variadic", m.line);
                    }
                    if (p.defaultValue){
                        throwAtLine(EX_TYPE, cls.name + "._index_() parameters cannot have default values", m.line);
                    }
                }
                if (m.params.size() == 1 &&
                    (m.returnType.empty() || m.returnType == "void")){
                    throwAtLine(EX_TYPE, cls.name + "._index_() getter must return a value", m.line);
                }
                _classIndexOverloads[cls.name].push_back({m.params, m.returnType});
            }
            else if (m.name == "_call_"){
                if (m.returnType.empty() || m.returnType == "void"){
                    throwAtLine(EX_TYPE, cls.name + "._call_() must return a value", m.line);
                }
                _classCallReturns[cls.name] = m.returnType;
            }
            else if (m.name == "_neg_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._neg_() must take 0 parameters", m.line);
                }
                if (m.returnType != selfName && lastTypeSegment(m.returnType) != selfName){
                    throwAtLine(EX_TYPE,
                        cls.name + "._neg_() must return '" + selfName + "', got '" +
                        m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_not_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._not_() must take 0 parameters", m.line);
                }
                if (m.returnType.empty() || m.returnType == "void"){
                    throwAtLine(EX_TYPE, cls.name + "._not_() must return a value", m.line);
                }
            }
            else if (m.name == "_startWith_" || m.name == "_endWith_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must take 0 parameters", m.line);
                }
                if (!m.returnType.empty() && m.returnType != "void"){
                    throwAtLine(EX_TYPE,
                        cls.name + "." + m.name + "() must return 'void', got '" +
                        m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_bool_"){
                if (m.params.size() != 0){
                    throwAtLine(EX_TYPE, cls.name + "._bool_() must take 0 parameters", m.line);
                }
                if (m.returnType != "bool"){
                    throwAtLine(EX_TYPE, cls.name + "._bool_() must return 'bool', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_string_"){
                if (m.params.size() != 0){
                    throwAtLine(EX_TYPE, cls.name + "._string_() must take 0 parameters", m.line);
                }
                if (m.returnType != "string"){
                    throwAtLine(EX_TYPE, cls.name + "._string_() must return 'string', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_begin_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._begin_() must take 0 parameters", m.line);
                }
                if (m.returnType.empty() || m.returnType == "void"){
                    throwAtLine(EX_TYPE, cls.name + "._begin_() must return an iterator value", m.line);
                }
            }
            else if (m.name == "_done_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._done_() must take 0 parameters", m.line);
                }
                if (m.returnType != "bool"){
                    throwAtLine(EX_TYPE, cls.name + "._done_() must return 'bool', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_current_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._current_() must take 0 parameters", m.line);
                }
                if (m.returnType.empty() || m.returnType == "void"){
                    throwAtLine(EX_TYPE, cls.name + "._current_() must return a value", m.line);
                }
            }
            else if (m.name == "_next_"){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._next_() must take 0 parameters", m.line);
                }
                if (!m.returnType.empty() && m.returnType != "void"){
                    throwAtLine(EX_TYPE, cls.name + "._next_() must return 'void', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_eq_" || m.name == "_ne_" ||
                     m.name == "_lt_" || m.name == "_le_" ||
                     m.name == "_gt_" || m.name == "_ge_"){
                if (m.params.size() != 1){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must take exactly 1 parameter", m.line);
                }
                if (m.params[0].isVariadic){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() parameter cannot be variadic", m.line);
                }
                if (m.returnType != "bool"){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must return 'bool', got '" + m.returnType + "'", m.line);
                }
                const std::string& pt = m.params[0].type;
                if (pt != selfName && lastTypeSegment(pt) != selfName){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() parameter must be of type '" + selfName + "', got '" + pt + "'", m.line);
                }

                // ??`_eq_` ?`self == o`?
                //   Vox ?_eq_ ?operator==?self == o ?operator==
                //   ??
                if (m.body){
                    const std::string pname = m.params[0].name;
                    std::function<bool(const AstNodePtr&)> hasSelfCompare =
                        [&](const AstNodePtr& n) -> bool {
                            if (!n) return false;
                            if (auto b = std::dynamic_pointer_cast<BinaryNode>(n)){
                                bool isCompare =
                                    b->op == TokenType::EqualEqual || b->op == TokenType::NotEqual ||
                                    b->op == TokenType::Less       || b->op == TokenType::LessEqual ||
                                    b->op == TokenType::Greater    || b->op == TokenType::GreaterEqual;
                                if (isCompare){
                                    auto isSelf = [](const AstNodePtr& x){
                                        return (bool)std::dynamic_pointer_cast<SelfNode>(x);
                                    };
                                    auto isParam = [&](const AstNodePtr& x){
                                        auto v = std::dynamic_pointer_cast<VariableNode>(x);
                                        return v && v->name == pname;
                                    };
                                    if ((isSelf(b->left) && (isSelf(b->right) || isParam(b->right))) ||
                                        (isParam(b->left) && isSelf(b->right))){
                                        return true;
                                    }
                                }
                            }
                            for (const auto& c : getChildren(n)){
                                if (hasSelfCompare(c)) return true;
                            }
                            return false;
                        };

                    if (hasSelfCompare(m.body)){
                        throwAtLine(EX_TYPE,
                            cls.name + "." + m.name + "() compares 'self' with '" + pname +
                            "' using a comparison operator that maps back to " + m.name +
                            "() ?this is infinite recursion.\n"
                            "  Compare fields instead, e.g. `self.x == " + pname + ".x`.",
                            m.line);
                    }
                }
            }
            else if (m.name == "_add_" || m.name == "_sub_" ||
                     m.name == "_mul_" || m.name == "_div_" ||
                     m.name == "_mod_"){
                if (m.params.size() != 1){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must take exactly 1 parameter", m.line);
                }
                if (m.params[0].isVariadic){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() parameter cannot be variadic", m.line);
                }
                if (m.returnType != selfName && lastTypeSegment(m.returnType) != selfName){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must return '" + selfName + "', got '" + m.returnType + "'", m.line);
                }
                const std::string& pt = m.params[0].type;
                if (pt != selfName && lastTypeSegment(pt) != selfName){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() parameter must be of type '" + selfName + "', got '" + pt + "'", m.line);
                }

                //  `_add_`  `self + o` _add_?
                TokenType want = TokenType::Plus;
                if (m.name == "_sub_") want = TokenType::Sub;
                else if (m.name == "_mul_") want = TokenType::Mul;
                else if (m.name == "_div_") want = TokenType::Div;
                else if (m.name == "_mod_") want = TokenType::Mod;
                if (m.body){
                    const std::string pname = m.params[0].name;
                    std::function<bool(const AstNodePtr&)> rec =
                        [&](const AstNodePtr& n) -> bool {
                            if (!n) return false;
                            if (auto b = std::dynamic_pointer_cast<BinaryNode>(n)){
                                if (b->op == want){
                                    auto isSelf = [](const AstNodePtr& x){
                                        return (bool)std::dynamic_pointer_cast<SelfNode>(x);
                                    };
                                    auto isParam = [&](const AstNodePtr& x){
                                        auto v = std::dynamic_pointer_cast<VariableNode>(x);
                                        return v && v->name == pname;
                                    };
                                    if ((isSelf(b->left) && (isSelf(b->right) || isParam(b->right))) ||
                                        (isParam(b->left) && isSelf(b->right))){
                                        return true;
                                    }
                                }
                            }
                            for (const auto& c : getChildren(n)) if (rec(c)) return true;
                            return false;
                        };
                    if (rec(m.body)){
                        std::string opText =
                            m.name == "_add_" ? "+" :
                            m.name == "_sub_" ? "-" :
                            m.name == "_mul_" ? "*" :
                            m.name == "_div_" ? "/" : "%";
                        std::string expr = "self " + opText + " " + pname;
                        std::string srcLine = getLine(m.line);
                        int ecol = (int)srcLine.find("self");
                        if (ecol == (int)std::string::npos) ecol = 0;
                        throwAtPos(EX_TYPE,
                            cls.name + "." + m.name + "() recursively calls itself via '" +
                            expr + "' ?this would recurse forever. "
                            "Build and return a new " + cls.name + " instead. ^^",
                            m.line, ecol, (int)expr.size());
                    }
                }
            }
        }
    }

    void checkAllMagicMethods(const AstNodePtr& node){
        if (!node) return;
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            checkClassMagicMethods(*cls);
            return;   // class ?
        }
        for (const auto& c : getChildren(node)){
            checkAllMagicMethods(c);
        }
    }

    AstNodePtr defaultValue(const std::string& typeName){
        if (typeName == "bool") return std::make_shared<BoolNode>(false);
        if (typeName == "int"   || typeName == "int8"   || typeName == "int16" ||
            typeName == "int32" || typeName == "int64"  ||
            typeName == "uint8" || typeName == "uint16" ||
            typeName == "uint32"|| typeName == "uint64")
            return std::make_shared<NumberNode>(0);
        if (typeName == "float")  return std::make_shared<FloatNode>(0.0, true);
        if (typeName == "double") return std::make_shared<FloatNode>(0.0, false);
        return nullptr;
    }

    // ========== ?==========

    static int nodeLine(const AstNodePtr& n){
        if (!n) return 0;
        if (auto v = std::dynamic_pointer_cast<ReturnNode>(n))         return v->line;
        if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(n))   return v->line;
        if (auto v = std::dynamic_pointer_cast<AssignmentNode>(n))     return v->line;
        if (auto v = std::dynamic_pointer_cast<BreakNode>(n))          return v->line;
        if (auto v = std::dynamic_pointer_cast<ContinueNode>(n))       return v->line;
        if (auto v = std::dynamic_pointer_cast<RaiseNode>(n))          return v->line;
        if (auto v = std::dynamic_pointer_cast<ExpressionStatementNode>(n)){
            if (v->expr){
                if (auto c = std::dynamic_pointer_cast<CallNode>(v->expr))     return c->line;
                if (auto b = std::dynamic_pointer_cast<BinaryNode>(v->expr))   return b->line;
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(v->expr))   return ix->line;
                if (auto vv = std::dynamic_pointer_cast<VariableNode>(v->expr))return vv->line;
            }
        }
        return 0;
    }

    std::string getLine(int line) const {
        if (line <= 0) return "";
        std::size_t start = 0;
        int currentLine = 1;
        while (currentLine < line){
            std::size_t pos = _text.find('\n', start);
            if (pos == std::string::npos) return "";
            start = pos + 1;
            ++currentLine;
        }
        std::size_t end = _text.find('\n', start);
        if (end == std::string::npos) end = _text.size();

        // ??\rser ?_text ?
        //    ?Lexer ?CRLF ?
        std::size_t realEnd = end;
        while (realEnd > start && _text[realEnd - 1] == '\r'){
            realEnd--;
        }

        // ? Tab ?4 13A1?
        //
        //   token ?col ?\t ?1 ?
        //   ?\t ?4 ???tab?
        //   ?^~~~ 1?3 ??tab121 token?
        //
        //   17?
        //   formatDiagnostic() ?caret ?
        //       src[i] == '\t' ? '\t' : ' '
        //   ?caret ?\t?
        //   ? ???x ??
        //   \t ?tab stop?tab ?/8?
        //
        //   ?inferCol()?src.find(needle) ?
        //   ?tab 1??1
        //   ?token.col ?
        return _text.substr(start, realEnd - start);
    }

    // ?
    //   - parse rent() ?token?
    //   - typeCheck 0411_pos ?ENDcurrent() ?
    //     ?message ?x' / 'string' / 's::A' / 'func' ?
    //     ?
    [[noreturn]] void raise(int kind, const std::string& message, int line) const {
        if (current().type == TokenType::END){
            std::string lineStr = getLine(line);

            // ?message 
            std::vector<std::string> words;
            std::size_t p = 0;
            while ((p = message.find('\'', p)) != std::string::npos){
                auto e = message.find('\'', p + 1);
                if (e == std::string::npos) break;
                std::string w = message.substr(p + 1, e - p - 1);
                // ?/ ?/ ?
                if (!w.empty() && w.size() < 60 && w.find(' ') == std::string::npos){
                    words.push_back(w);
                }
                p = e + 1;
            }

            // ?
            for (const auto& w : words){
                // ?
                auto pos = lineStr.find(w);
                if (pos != std::string::npos){
                    throw CompileError(kind, message, _fileName, lineStr, line,
                                       (int)pos, (int)w.size(), "");
                }
                // ?"s::A" ?"s.A" eCheck ?"::"?"."?
                if (w.find("::") != std::string::npos){
                    std::string w2;
                    for (std::size_t i = 0; i < w.size(); ++i){
                        if (w[i] == ':' && i + 1 < w.size() && w[i + 1] == ':'){
                            w2 += '.';
                            ++i;
                        } else {
                            w2 += w[i];
                        }
                    }
                    auto pos2 = lineStr.find(w2);
                    if (pos2 != std::string::npos){
                        throw CompileError(kind, message, _fileName, lineStr, line,
                                           (int)pos2, (int)w2.size(), "");
                    }
                }
            }

            // ?message ?
            int start = 0;
            while (start < (int)lineStr.size() &&
                   (lineStr[start] == ' ' || lineStr[start] == '\t')){
                start++;
            }
            int end = (int)lineStr.size();
            while (end > start &&
                   (lineStr[end - 1] == ' ' || lineStr[end - 1] == '\r')){
                end--;
            }
            int newLen = end - start;
            if (newLen <= 0) newLen = 1;
            throw CompileError(kind, message, _fileName, lineStr, line,
                               start, newLen, "");
        }

        int col = current().col;
        int len = current().value.empty() ? 1 : (int)current().value.size();
        throw CompileError(kind, message, _fileName, getLine(line), line, col, len, "");
    }

    [[noreturn]] void raise(int kind, const std::string& message) const {
        raise(kind, message, current().line);
    }

    // ??current ?_lastToken ?
    [[noreturn]] void raise(int kind, const std::string& message, int line,
                            int caretCol, const std::string& caretHint = "") const {
        int len = 1;
        if (current().line == line && current().col == caretCol) {
            len = current().value.empty() ? 1 : (int)current().value.size();
        } else if (_lastToken.line == line && _lastToken.col == caretCol) {
            // ?advance() ?_lastToken ?
            len = _lastToken.value.empty() ? 1 : (int)_lastToken.value.size();
        }
        throw CompileError(kind, message, _fileName, getLine(line), line,
                           caretCol, len, caretHint);
    }
};

inline bool Parser::blockAlwaysReturns(const std::shared_ptr<BlockNode>& blk){
    if (!blk || blk->statements.empty()) return false;
    for (const auto& s : blk->statements){
        if (Parser::stmtAlwaysReturns(s)) return true;
    }
    return false;
}

// stmtAlwaysReturns hile(true) ?break ?return

inline bool Parser::stmtAlwaysReturns(const AstNodePtr& node){
    if (!node) return false;

    if (std::dynamic_pointer_cast<ReturnNode>(node)) return true;
    if (std::dynamic_pointer_cast<RaiseNode>(node))  return true;

    if (auto blk = std::dynamic_pointer_cast<BlockNode>(node)){
        return Parser::blockAlwaysReturns(blk);
    }

    if (auto ifn = std::dynamic_pointer_cast<IfNode>(node)){
        if (!ifn->elseBranch) return false;           // ?else ??
        bool thenR = Parser::blockAlwaysReturns(ifn->thenBody);
        bool elseR = false;
        if (auto elseBlk = std::dynamic_pointer_cast<BlockNode>(ifn->elseBranch)){
            elseR = Parser::blockAlwaysReturns(elseBlk);
        } else if (auto elseIf = std::dynamic_pointer_cast<IfNode>(ifn->elseBranch)){
            elseR = Parser::stmtAlwaysReturns(elseIf);
        }
        return thenR && elseR;
    }

    // try { ... } catch (...) { ... } finally { ... } ??
    // tch??
    return false;
}

#endif
